#include "price_message.h"
#include <math.h>
#include <stdio.h>

namespace {
	constexpr double WHOLE_PRICE_MIN = 1000.0; // From here up, the cents don't matter in the compact text
}

// Check whether the compact text shows a price without decimals
bool isPriceShownWhole(double price) {
	return fabs(price) >= WHOLE_PRICE_MIN;
}

// Build the full price text, like " BTC $ 98,765.43  (-1.23%)"
void buildFullPriceText(char *text, size_t textSize, const char *tickerLabel, const char *price, const char *changePercentage) {
	snprintf(text, textSize, " %s $ %s  (%s%%)", tickerLabel, price, changePercentage);
}

// Build the compact price text, like "BTC $98,765 -1.2%"
void buildCompactPriceText(char *text, size_t textSize, const char *tickerLabel, const char *price, const char *changePercentage) {
	snprintf(text, textSize, "%s $%s %s%%", tickerLabel, price, changePercentage);
}

// Check whether the compact text should replace the full one (only when that makes the whole text fit the display)
bool shouldUseCompactPrice(uint16_t fullColumns, uint16_t compactColumns, uint16_t displayColumns) {
	return fullColumns > displayColumns && compactColumns <= displayColumns;
}