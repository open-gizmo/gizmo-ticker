#include "api.h"
#include <Arduino.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <StreamUtils.h>
#include <WiFiClientSecure.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "../config/config.h"
#include "../matrix/matrix.h"
#include "market_error.h"
#include "market_refresh.h"
#include "../serial/serial.h"
#include "../utils/utils.h"
#include <gizmo/text.h>

/*
The main loop never performs the blocking HTTP request directly.
Instead it schedules a refresh task, keeps rendering the last cached snapshot,
and only surfaces an error when no cached market data is available yet, or when that data is old.
*/

const char marketApiUrlTemplate[] = "https://api.coingecko.com/api/v3/coins/markets?vs_currency=usd&ids=%s&price_change_percentage=24h"; // Market API URL template
const char apiKeyHeaderName[] = "x-cg-demo-api-key"; // CoinGecko demo key header
const char *transferEncodingHeader[] = { "Transfer-Encoding" }; // Header of the reply to keep, which says whether it comes in chunks

namespace {
	constexpr uint32_t API_TASK_STACK_SIZE = 8192;
	constexpr uint16_t REPLY_TIMEOUT_MS = 5000; // Longest wait for the reply
	constexpr unsigned long TLS_HANDSHAKE_TIMEOUT_S = 10; // Longest wait for the secure connection (the default is 2 minutes, with no error on the matrix meanwhile)

	// Shared market-data struct
	struct MarketDataRuntimeState {
		MarketTickerData cachedData = { "BTC", 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
		bool hasCachedData = false;
		MarketRefreshSchedule refreshSchedule = { false, true, 0, 0, false, 0 }; // A fetch right away
		char lastErrorMessage[BUF_SIZE] = ""; // Error of the last failed fetch, shown while there is no data and in the stale data warning (cleared by a success, and when a new fetch is asked for)
		portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
	};

	// Create the shared market data state instance
	MarketDataRuntimeState marketState;

	// Check whether the cache is stale enough that a refresh should be scheduled
	bool shouldScheduleMarketDataRefresh() {
		portENTER_CRITICAL(&marketState.mux);
		const unsigned long currentMillis = millis(); // Read inside the lock so it is never older than a time stored by the worker
		const bool refreshDue = isMarketRefreshDue(marketState.refreshSchedule, currentMillis);
		portEXIT_CRITICAL(&marketState.mux);
		return refreshDue;
	}

	// Return the last cached snapshot, if one is available
	bool readCachedMarketData(MarketTickerData &marketData) {
		portENTER_CRITICAL(&marketState.mux);

		// If cached data is available, copy it to the output parameter
		const bool dataAvailable = marketState.hasCachedData;
		if (dataAvailable) {
			marketData = marketState.cachedData;
		}

		// Return whether cached data was available
		portEXIT_CRITICAL(&marketState.mux);
		return dataAvailable;
	}

	// Read the error of the last fetch, and return whether there is one
	bool readLastRefreshError(char *message, size_t messageLength) {
		portENTER_CRITICAL(&marketState.mux);
		gizmo::copyString(message, marketState.lastErrorMessage, messageLength);
		portEXIT_CRITICAL(&marketState.mux);
		return message[0] != '\0';
	}

	// Store a successful refresh result and schedule the next periodic update
	void completeMarketDataRefreshSuccess(const MarketTickerData &marketData, unsigned long refreshedAt) {
		portENTER_CRITICAL(&marketState.mux);
		marketState.cachedData = marketData;
		marketState.hasCachedData = true;
		marketState.lastErrorMessage[0] = '\0';
		completeMarketRefresh(marketState.refreshSchedule, MarketRefreshResult::Success, refreshedAt);
		portEXIT_CRITICAL(&marketState.mux);
	}

	// Drop an outdated refresh result and schedule a new fetch right away (the data on screen keeps its age)
	void discardMarketDataRefresh() {
		portENTER_CRITICAL(&marketState.mux);
		cancelMarketRefresh(marketState.refreshSchedule);
		portEXIT_CRITICAL(&marketState.mux);
	}

	// Store a refresh failure so the main loop can retry later without blocking
	void completeMarketDataRefreshFailure(const char *message, MarketRefreshResult result, const char *cryptoCoin, unsigned long failedAt) {
		portENTER_CRITICAL(&marketState.mux);
		completeMarketRefresh(marketState.refreshSchedule, result, failedAt);
		gizmo::copyString(marketState.lastErrorMessage, message, sizeof(marketState.lastErrorMessage));

		// Drop the prices of another coin (the coin changed and its first fetch failed), so the error shows instead of the wrong coin
		if (strcmp(marketState.cachedData.tickerLabel, getCryptoTickerLabel(cryptoCoin)) != 0) {
			marketState.hasCachedData = false;
			forgetMarketData(marketState.refreshSchedule);
		}
		portEXIT_CRITICAL(&marketState.mux);
	}
}

// Get the main market data used by the ticker, and return the HTTP status code (or the error of the HTTP client, or MARKET_ERROR_UNREADABLE_ANSWER)
static int fetchMarketData(JsonDocument &doc, const char *cryptoCoin) {
	char url[220];
	WiFiClientSecure clientSecure;
	HTTPClient http;

	// Filter just the needed data to save memory and speed up parsing
	JsonDocument filter;
	filter[0]["current_price"] = true;
	filter[0]["price_change_percentage_24h_in_currency"] = true;
	filter[0]["price_change_24h"] = true;
	filter[0]["market_cap"] = true;
	filter[0]["high_24h"] = true;
	filter[0]["low_24h"] = true;
	filter[0]["total_volume"] = true;
	filter[0]["ath"] = true;
	filter[0]["atl"] = true;

	// Prepare the HTTP request
	snprintf(url, sizeof(url), marketApiUrlTemplate, getCryptoApiId(cryptoCoin));
	printLogfln("Requesting URL: %s", url);
	clientSecure.setInsecure();
	clientSecure.setHandshakeTimeout(TLS_HANDSHAKE_TIMEOUT_S);
	http.begin(clientSecure, url);
	http.setTimeout(REPLY_TIMEOUT_MS);
	http.addHeader("Accept", "application/json");
	http.addHeader(apiKeyHeaderName, getDeviceConfig().apiKey);
	http.collectHeaders(transferEncodingHeader, 1);

	// Send the request
	const int httpCode = http.GET();
	if (httpCode != HTTP_CODE_OK) {
		printLogfln("HTTP call error: %d", httpCode);
		http.end();
		return httpCode;
	}

	// CoinGecko can reply using chunked transfer encoding, decode it before JSON parsing (only then: the decoder fails on a plain reply)
	ChunkDecodingStream decodedStream(http.getStream());
	const bool isChunked = http.header(transferEncodingHeader[0]).equalsIgnoreCase("chunked");
	Stream &reply = isChunked ? static_cast<Stream &>(decodedStream) : http.getStream();
	DeserializationError error = deserializeJson(doc, reply, DeserializationOption::Filter(filter));

	// End the HTTP connection
	http.end();
	if (error) {
		printLogfln("Error while parsing the JSON: %s", error.c_str());
		return MARKET_ERROR_UNREADABLE_ANSWER;
	}
	return httpCode;
}

// Setup the web client
void setupWebClient() {
	portENTER_CRITICAL(&marketState.mux);
	resetMarketRefreshSchedule(marketState.refreshSchedule);
	portEXIT_CRITICAL(&marketState.mux);
}

// Fetch the market data again as soon as possible (for example after a coin or API key change)
void requestMarketDataRefresh() {
	portENTER_CRITICAL(&marketState.mux);
	requestMarketRefresh(marketState.refreshSchedule);
	marketState.lastErrorMessage[0] = '\0'; // The last error may no longer be true (it was for the old API key or coin)
	portEXIT_CRITICAL(&marketState.mux);
}

// Build the warning shown before old data (the refreshes keep failing), and return whether there is one
bool getStaleDataWarning(char *message, size_t messageLength) {
	char lastErrorMessage[BUF_SIZE];

	// Read the age of the data and the last error while holding the lock
	portENTER_CRITICAL(&marketState.mux);
	const unsigned long currentMillis = millis();
	const bool isStale = isMarketDataStale(marketState.refreshSchedule, currentMillis);
	const uint32_t ageMinutes = getMarketDataAgeMinutes(marketState.refreshSchedule, currentMillis);
	gizmo::copyString(lastErrorMessage, marketState.lastErrorMessage, sizeof(lastErrorMessage));
	portEXIT_CRITICAL(&marketState.mux);

	// Nothing to warn about while the data is fresh
	if (!isStale) {
		return false;
	}

	// Say how old the prices are, and why
	snprintf(message, messageLength, "Prices from %lu min ago. %s", static_cast<unsigned long>(ageMinutes), lastErrorMessage[0] != '\0' ? lastErrorMessage : "Retrying...");
	return true;
}

// Fetch and parse the market data, and return HTTP_CODE_OK or why it failed (see buildMarketErrorMessage)
static int getStockDataAPI(MarketTickerData &marketData, const char *cryptoCoin) {
	JsonDocument marketDoc;

	// Fetch the market data
	const int resultCode = fetchMarketData(marketDoc, cryptoCoin);
	if (resultCode != HTTP_CODE_OK) {
		return resultCode;
	}

	// Parse the result into the output model
	if (!parseMarketData(marketDoc.as<JsonVariantConst>(), cryptoCoin, marketData)) {
		printLogfln("Missing CoinGecko market data item");
		return MARKET_ERROR_UNREADABLE_ANSWER;
	}
	return resultCode;
}

// Worker task that performs the blocking HTTP request away from the main loop
static void marketDataRefreshWorker(void *parameter) {
	MarketTickerData refreshedMarketData;

	// Read the selected coin once, so the URL and the label always match
	char cryptoCoin[CRYPTO_COIN_SIZE];
	gizmo::copyString(cryptoCoin, getDeviceConfig().cryptoCoin, sizeof(cryptoCoin));
	const int resultCode = getStockDataAPI(refreshedMarketData, cryptoCoin);
	const unsigned long currentMillis = millis();

	// Discard the result if the coin changed during the fetch, and fetch the new coin right away
	if (strcmp(cryptoCoin, getDeviceConfig().cryptoCoin) != 0) {
		printLogfln("Coin changed during the fetch, discarding %s data", cryptoCoin);
		discardMarketDataRefresh();
		vTaskDelete(nullptr);
		return;
	}

	// Store the result and schedule the next update
	if (resultCode == HTTP_CODE_OK) {
		completeMarketDataRefreshSuccess(refreshedMarketData, currentMillis);
	} else {
		char errorMessage[BUF_SIZE];
		buildMarketErrorMessage(errorMessage, sizeof(errorMessage), resultCode);
		completeMarketDataRefreshFailure(errorMessage, isMarketRequestRefused(resultCode) ? MarketRefreshResult::Refused : MarketRefreshResult::Failure, cryptoCoin, currentMillis);
	}

	// Delete the worker task when done
	vTaskDelete(nullptr);
}

// Start a background refresh if one is not already running
static bool scheduleMarketDataRefresh() {
	portENTER_CRITICAL(&marketState.mux);

	// If refresh already in progress, return true
	if (marketState.refreshSchedule.isFetchInProgress) {
		portEXIT_CRITICAL(&marketState.mux);
		return true;
	}

	// Otherwise, mark that a refresh is now in progress
	startMarketRefresh(marketState.refreshSchedule);
	portEXIT_CRITICAL(&marketState.mux);

	// Start the background worker task
	if (xTaskCreate(marketDataRefreshWorker, "marketDataFetch", API_TASK_STACK_SIZE, nullptr, 1, nullptr) != pdPASS) {
		const char errorMessageSchedule[] = "Unable to refresh market data. Retrying...";
		completeMarketDataRefreshFailure(errorMessageSchedule, MarketRefreshResult::Failure, getDeviceConfig().cryptoCoin, millis());
		return false;
	}

	// Task started successfully
	return true;
}

// Call the API to get the data
bool callAPI(MarketTickerData &marketData) {
	char errorMessage[BUF_SIZE];

	// Check if the API key is present
	if (getDeviceConfig().apiKey[0] == '\0') {
		const char errorMessageApi[] = "No CoinGecko API key yet. Add it on the web page, http://gizmo-ticker.local";
		printLogfln(errorMessageApi);
		printOnLedMatrix(errorMessageApi, sizeof(errorMessageApi)); // Print the message on the matrix
		return false; // If error, return false
	}

	// Start a background refresh whenever the cache is empty or stale
	if (shouldScheduleMarketDataRefresh()) {
		printLogfln("Scheduling market data refresh...");
		scheduleMarketDataRefresh();
	}

	// Show the data, if there is any
	if (readCachedMarketData(marketData)) {
		return true;
	}

	// Otherwise show why, over and over until a fetch works (shown once, it left the matrix dark until the next failure)
	if (readLastRefreshError(errorMessage, sizeof(errorMessage))) {
		printLogfln("%s", errorMessage);
		printOnLedMatrix(errorMessage, strlen(errorMessage) + 1);
	}
	return false;
}