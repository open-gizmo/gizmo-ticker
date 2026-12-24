#ifndef MARKET_ERROR_H
#define MARKET_ERROR_H

#include <stddef.h>

// Why a market data fetch failed, in words for the matrix (kept free of the hardware so the native tests can check it)

// Results of a fetch that are not HTTP status codes (the HTTP client uses the negative numbers for its own errors, such as no connection)
constexpr int MARKET_ERROR_UNREADABLE_ANSWER = 0; // CoinGecko answered, but without the data of the coin

bool isMarketRequestRefused(int resultCode);
void buildMarketErrorMessage(char *message, size_t messageLength, int resultCode);

#endif