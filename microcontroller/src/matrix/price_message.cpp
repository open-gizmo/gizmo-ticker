#include "price_message.h"
#include <math.h>
#include <stdio.h>

namespace {
	constexpr double WHOLE_PRICE_MIN = 1000.0; // From here up, the cents don't matter in the compact text
	constexpr double THOUSAND = 1000.0;
	constexpr int MAX_DROPPED_DECIMALS = 3; // A price below $1 has 4 significant digits: keep at least one
	constexpr size_t NUMBER_SIZE = 32;
	constexpr const char *CURRENCY_SIGNS[] = { "$", "" }; // Both are tried at every precision

	// One way to write the price: the number to format, and what follows it
	struct PriceStep {
		double value;
		int decimals;
		const char *suffix;
	};

	// Get the ways to write the price, from the most to the least precise, and return whether there is one at this index
	bool getPriceStep(double price, int priceDecimals, int index, PriceStep &step) {
		// Below $1,000: one decimal less each time
		if (!isPriceShownWhole(price)) {
			step = { price, priceDecimals - index, "" };
			return index <= MAX_DROPPED_DECIMALS && step.decimals >= 0;
		}

		// From $1,000 up: 125,432.10, then 125,432, then 125.4K, then 125K
		const PriceStep steps[] = { { price, priceDecimals, "" }, { price, 0, "" }, { price / THOUSAND, 1, "K" }, { price / THOUSAND, 0, "K" } };
		if (index >= static_cast<int>(sizeof(steps) / sizeof(steps[0]))) {
			return false;
		}
		step = steps[index];
		return true;
	}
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

// Build the price alone, as precise as it fits the display, like "$98,765.43" on 8 modules and "98,765" on 4 (the digits count more than the dollar sign), and return whether one fits
bool buildHeldPriceText(char *text, size_t textSize, double price, int priceDecimals, uint16_t displayColumns, NumberFormatter formatNumber, TextMeasurer measureText) {
	PriceStep step;
	for (int index = 0; getPriceStep(price, priceDecimals, index, step); index++) {
		char number[NUMBER_SIZE];
		formatNumber(step.value, step.decimals, number, sizeof(number));

		// Try with the dollar sign, then without
		for (const char *currency : CURRENCY_SIGNS) {
			snprintf(text, textSize, "%s%s%s", currency, number, step.suffix);
			if (measureText(text) <= displayColumns) {
				return true;
			}
		}
	}
	return false;
}