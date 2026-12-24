#ifndef PRICE_MESSAGE_H
#define PRICE_MESSAGE_H

#include <stddef.h>
#include <stdint.h>

// The text of the price section, kept free of hardware headers so the native tests can use it

// What the price text needs from the firmware: the number format of the settings, and the width of a text on the display
using NumberFormatter = void (*)(double value, int decimals, char *output, size_t outputSize);
using TextMeasurer = uint16_t (*)(const char *text);

bool isPriceShownWhole(double price);
void buildFullPriceText(char *text, size_t textSize, const char *tickerLabel, const char *price, const char *changePercentage);
void buildCompactPriceText(char *text, size_t textSize, const char *tickerLabel, const char *price, const char *changePercentage);
bool shouldUseCompactPrice(uint16_t fullColumns, uint16_t compactColumns, uint16_t displayColumns);
bool buildHeldPriceText(char *text, size_t textSize, double price, int priceDecimals, uint16_t displayColumns, NumberFormatter formatNumber, TextMeasurer measureText);

#endif