#include "matrix.h"
#include "price_message.h"
#include "../config/config.h"
#include "../utils/utils.h"
#include "../api/api.h"
#include "../serial/serial.h"
#include <gizmo/format.h>
#include <gizmo/text.h>
#include <SPI.h>

namespace {
	// The display, created at boot for the saved number of modules (MD_Parola keeps it for its whole life)
	MD_Parola *matrix = nullptr;

	// Whether the stale data warning was shown in the current cycle (it opens each cycle while the data is old)
	bool isStaleWarningShown = false;

	constexpr uint16_t PRICE_MESSAGE_PAUSE = 30000;
	constexpr byte MAX_NUMBER_SIZE = 30;
	constexpr uint8_t COLUMNS_PER_MODULE = 8;

	// Brightness change requested by the web server task, applied by the main loop (MD_MAX72XX is not thread-safe)
	volatile bool isIntensityChangePending = false;

	// Get the width of the display, in columns
	uint16_t getDisplayColumns() {
		return getDeviceConfig().matrixModules * COLUMNS_PER_MODULE;
	}

	// Format the current price message (the compact text when only that one fits the display whole, as on 12 modules)
	void formatPriceMessage(char *message, size_t messageLength, const MarketTickerData &marketData) {
		char tempString[MAX_NUMBER_SIZE];
		char tempString2[MAX_NUMBER_SIZE];
		formatPrice(marketData.currentPrice, tempString, MAX_NUMBER_SIZE);
		formatCurrency(marketData.priceChangePercentage24h, tempString2, MAX_NUMBER_SIZE);
		buildFullPriceText(message, messageLength, marketData.tickerLabel, tempString, tempString2);
		if (matrix == nullptr) {
			return; // Not set up yet: no width to fit
		}

		// Build the compact text: no cents on large prices, one decimal on the change
		char compactMessage[BUF_SIZE];
		const int priceDecimals = isPriceShownWhole(marketData.currentPrice) ? 0 : gizmo::getSignificantDecimals(marketData.currentPrice);
		formatWithDecimals(marketData.currentPrice, priceDecimals, tempString, MAX_NUMBER_SIZE);
		formatWithDecimals(marketData.priceChangePercentage24h, 1, tempString2, MAX_NUMBER_SIZE);
		buildCompactPriceText(compactMessage, sizeof(compactMessage), marketData.tickerLabel, tempString, tempString2);

		// Use it when it makes the price and the change fit together
		if (shouldUseCompactPrice(matrix->getTextColumns(message), matrix->getTextColumns(compactMessage), getDisplayColumns())) {
			gizmo::copyString(message, compactMessage, messageLength);
		}
	}

	// Format the price alone, as it fits the display, and return whether it does
	bool formatHeldPriceMessage(char *message, size_t messageLength, const MarketTickerData &marketData) {
		if (matrix == nullptr) {
			return false; // Not set up yet: no width to fit
		}

		// Format with the separators of the settings, and measure with the font of the display
		return buildHeldPriceText(
			message, messageLength, marketData.currentPrice, gizmo::getSignificantDecimals(marketData.currentPrice), getDisplayColumns(),
			[](double value, int decimals, char *output, size_t outputSize) { formatWithDecimals(value, decimals, output, static_cast<byte>(outputSize)); },
			[](const char *text) -> uint16_t { return matrix->getTextColumns(text); }
		);
	}

	// Format the price change message
	void formatChangeMessage(char *message, size_t messageLength, const MarketTickerData &marketData) {
		char tempString[MAX_NUMBER_SIZE];
		formatPrice(marketData.priceChange24h, tempString, MAX_NUMBER_SIZE);
		snprintf(message, messageLength, "Daily Change: $ %s", tempString);
	}

	// Format the market cap message
	void formatMarketCapMessage(char *message, size_t messageLength, const MarketTickerData &marketData) {
		char tempString[MAX_NUMBER_SIZE];
		formatCurrency(marketData.marketCap, tempString, MAX_NUMBER_SIZE);
		snprintf(message, messageLength, "Market Cap: $ %s", tempString);
	}

	// Format the daily high/low message
	void formatDailyHighLowMessage(char *message, size_t messageLength, const MarketTickerData &marketData) {
		char tempString[MAX_NUMBER_SIZE];
		char tempString2[MAX_NUMBER_SIZE];
		formatPrice(marketData.dailyHigh, tempString, MAX_NUMBER_SIZE);
		formatPrice(marketData.dailyLow, tempString2, MAX_NUMBER_SIZE);
		snprintf(message, messageLength, "Daily High: $ %s  -  Daily Low: $ %s", tempString, tempString2);
	}

	// Format the all-time high/low message (CoinGecko ath/atl, the markets API has no 52-week data)
	void formatYearHighLowMessage(char *message, size_t messageLength, const MarketTickerData &marketData) {
		char tempString[MAX_NUMBER_SIZE];
		char tempString2[MAX_NUMBER_SIZE];
		formatPrice(marketData.yearHigh, tempString, MAX_NUMBER_SIZE);
		formatPrice(marketData.yearLow, tempString2, MAX_NUMBER_SIZE);
		snprintf(message, messageLength, "All-Time High: $ %s  -  All-Time Low: $ %s", tempString, tempString2);
	}

	// Format the open price message
	void formatOpenMessage(char *message, size_t messageLength, const MarketTickerData &marketData) {
		char tempString[MAX_NUMBER_SIZE];
		formatPrice(marketData.openPrice, tempString, MAX_NUMBER_SIZE);
		snprintf(message, messageLength, "Open: $ %s", tempString);
	}

	// Check whether at least one section is enabled
	bool hasVisibleSection(const DeviceConfig &config) {
		return config.currentPriceVisible || config.priceChangeVisible || config.marketCapVisible || config.dailyHighLowVisible || config.yearHighLowVisible || config.openPriceVisible || config.volumeVisible;
	}

	// Format the volume message
	void formatVolumeMessage(char *message, size_t messageLength, const MarketTickerData &marketData) {
		char tempString[MAX_NUMBER_SIZE];
		formatCurrency(marketData.volume, tempString, MAX_NUMBER_SIZE);
		snprintf(message, messageLength, "Volume: $ %s", tempString);
	}
}

// Print the message on the matrix
void printOnLedMatrix(const char *message, const byte stringLength, uint16_t messageStill) {
	gizmo::copyString(currentMessage, message, stringLength); // Copy the message
	if (matrix == nullptr) {
		return; // Not set up yet: setupLedMatrix() shows the message it is given
	}
	matrix->displayText(currentMessage, scrollAlign, scrollDelay, messageStill, scrollEffect, scrollEffect); // Print the message on the matrix
}

// Set the intensity of the matrix
void setMatrixIntensity(uint8_t intensity) {
	if (matrix != nullptr) {
		matrix->setIntensity(intensity); // Set LED intensity (0-15, 15 is brightest)
	}
}

// Set the speed of the matrix
void setMatrixSpeed(uint8_t speed) {
	scrollDelay = map(speed, 0, 15, 100, 20); // Map 0-15 to 100-20ms (slower to faster)
}

// Setup the LED matrix
void setupLedMatrix() {
	const DeviceConfig config = getDeviceConfig();
	SPI.begin(CLK_PIN, -1, DATA_PIN); // The display only writes: no MISO, so its default pin stays free (MD_MAX72XX then reuses this bus)
	matrix = new MD_Parola(HARDWARE_TYPE, CS_PIN, config.matrixModules);
	matrix->begin(); // Start the LED matrix
	printLogfln("LED matrix: %u modules", config.matrixModules);
	setMatrixIntensity(config.matrixIntensity); // Set the intensity of the matrix
	setMatrixSpeed(config.scrollSpeed); // Set the saved scroll speed before the first message
	printOnLedMatrix("Initializing...", BUF_SIZE); // Print the message on the matrix
}

// Ask the main loop to apply the saved brightness (safe to call from other tasks, after the config is updated)
void queueMatrixIntensityChange() {
	isIntensityChangePending = true;
}

// Check whether the matrix finished the current animation cycle
bool isLedMatrixReadyForNextMessage() {
	// Apply a requested brightness change between frames (clear the flag first, so a change made meanwhile is applied next time)
	if (isIntensityChangePending) {
		isIntensityChangePending = false;
		setMatrixIntensity(getDeviceConfig().matrixIntensity);
	}

	// Animate the current message
	return matrix == nullptr || matrix->displayAnimate();
}

// Manage the LED matrix using already-available market data
void renderNextLedMatrixMessage(const MarketTickerData &marketData, const char *staleDataWarning) {
	// Get the current config
	const DeviceConfig &config = getDeviceConfig();

	// Single buffer for all the messages
	char message[BUF_SIZE];

	// Show a hint instead of freezing on the last message when every section is hidden
	if (!hasVisibleSection(config)) {
		const char noSectionMessage[] = "Nothing to show. Enable at least one section in the settings.";
		printOnLedMatrix(noSectionMessage, sizeof(noSectionMessage));
		return;
	}

	// Open the cycle with the warning while the data is old (the refreshes keep failing), then show the data as usual
	if (switchText == PRINT_PRICE && staleDataWarning != nullptr && !isStaleWarningShown) {
		printLogfln("Showing stale data warning...");
		printOnLedMatrix(staleDataWarning, BUF_SIZE);
		isStaleWarningShown = true;
		return;
	}
	if (switchText == PRINT_PRICE) {
		isStaleWarningShown = false;
	}

	// Print messages
	switch (switchText) {
		case PRINT_PRICE:
			switchText = PRINT_CHANGE; // Move to the next section

			// Show the data only if enabled
			if (config.currentPriceVisible) {
				printLogfln("Showing price section...");

				// A text wider than the display would rest on its last characters, so it scrolls by and the price alone rests after it
				char heldPrice[MAX_NUMBER_SIZE];
				formatPriceMessage(message, sizeof(message), marketData);
				const bool isWiderThanDisplay = matrix != nullptr && matrix->getTextColumns(message) > getDisplayColumns();
				if (isWiderThanDisplay && formatHeldPriceMessage(heldPrice, sizeof(heldPrice), marketData)) {
					printOnLedMatrix(message, sizeof(message));
					switchText = PRINT_HELD_PRICE;
				} else {
					printOnLedMatrix(message, sizeof(message), PRICE_MESSAGE_PAUSE);
				}
			}
			break;

		case PRINT_HELD_PRICE:
			// Rest on the price, unless it was hidden or changed to one that doesn't fit meanwhile
			if (config.currentPriceVisible && formatHeldPriceMessage(message, sizeof(message), marketData)) {
				printOnLedMatrix(message, sizeof(message), PRICE_MESSAGE_PAUSE);
			}

			// Move to the next section
			switchText = PRINT_CHANGE;
			break;

		case PRINT_CHANGE:
			// Show the data only if enabled
			if (config.priceChangeVisible) {
				printLogfln("Showing change section...");
				formatChangeMessage(message, sizeof(message), marketData);
				printOnLedMatrix(message, sizeof(message)); // Print the message on the matrix
			}

			// Move to the next section
			switchText = PRINT_MARKET_CAP;
			break;

		case PRINT_MARKET_CAP:
			// Show the data only if enabled
			if (config.marketCapVisible) {
				printLogfln("Showing market cap section...");
				formatMarketCapMessage(message, sizeof(message), marketData);
				printOnLedMatrix(message, sizeof(message)); // Print the message on the matrix
			}

			// Move to the next section
			switchText = PRINT_DAILY_HIGH_LOW;
			break;

		case PRINT_DAILY_HIGH_LOW:
			// Show the data only if enabled
			if (config.dailyHighLowVisible) {
				printLogfln("Showing daily high/low section...");
				formatDailyHighLowMessage(message, sizeof(message), marketData);
				printOnLedMatrix(message, sizeof(message)); // Print the message on the matrix
			}

			// Move to the next section
			switchText = PRINT_YEAR_HIGH_LOW;
			break;

		case PRINT_YEAR_HIGH_LOW:
			// Show the data only if enabled
			if (config.yearHighLowVisible) {
				printLogfln("Showing all-time high/low section...");
				formatYearHighLowMessage(message, sizeof(message), marketData);
				printOnLedMatrix(message, sizeof(message)); // Print the message on the matrix
			}

			// Move to the next section
			switchText = PRINT_OPEN;
			break;

		case PRINT_OPEN:
			// Show the data only if enabled
			if (config.openPriceVisible) {
				printLogfln("Showing open price section...");
				formatOpenMessage(message, sizeof(message), marketData);
				printOnLedMatrix(message, sizeof(message)); // Print the message on the matrix
			}

			// Move to the next section
			switchText = PRINT_VOLUME;
			break;

		case PRINT_VOLUME:
			// Show the data only if enabled
			if (config.volumeVisible) {
				printLogfln("Showing volume section...");
				formatVolumeMessage(message, sizeof(message), marketData);
				printOnLedMatrix(message, sizeof(message)); // Print the message on the matrix
			}

			// Move to the next section
			switchText = PRINT_PRICE;
			break;
	}
}