#include "market_error.h"
#include <stdio.h>

namespace {
	constexpr int HTTP_UNAUTHORIZED = 401;
	constexpr int HTTP_FORBIDDEN = 403;
	constexpr int HTTP_TOO_MANY_REQUESTS = 429;
}

// Check whether CoinGecko refused the request itself (a wrong API key, or too many requests): asking again soon would only be refused again
bool isMarketRequestRefused(int resultCode) {
	return resultCode == HTTP_UNAUTHORIZED || resultCode == HTTP_FORBIDDEN || resultCode == HTTP_TOO_MANY_REQUESTS;
}

// Say why a fetch failed, from its HTTP status code (or the negative error of the HTTP client)
void buildMarketErrorMessage(char *message, size_t messageLength, int resultCode) {
	if (resultCode == HTTP_UNAUTHORIZED || resultCode == HTTP_FORBIDDEN) {
		snprintf(message, messageLength, "CoinGecko refused the API key (error %d). Check it on the web page.", resultCode);
	} else if (resultCode == HTTP_TOO_MANY_REQUESTS) {
		snprintf(message, messageLength, "Too many requests to CoinGecko. Trying again in a few minutes.");
	} else if (resultCode < 0) {
		snprintf(message, messageLength, "Can't reach CoinGecko. Check the internet connection. Retrying...");
	} else if (resultCode == MARKET_ERROR_UNREADABLE_ANSWER) {
		snprintf(message, messageLength, "Can't read the answer of CoinGecko. Retrying...");
	} else {
		snprintf(message, messageLength, "CoinGecko answered with error %d. Retrying...", resultCode);
	}
}