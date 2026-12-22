#ifndef PRICE_MESSAGE_H
#define PRICE_MESSAGE_H

#include <stddef.h>
#include <stdint.h>

// The text of the price section, kept free of hardware headers so the native tests can use it

bool isPriceShownWhole(double price);
void buildFullPriceText(char *text, size_t textSize, const char *tickerLabel, const char *price, const char *changePercentage);
void buildCompactPriceText(char *text, size_t textSize, const char *tickerLabel, const char *price, const char *changePercentage);
bool shouldUseCompactPrice(uint16_t fullColumns, uint16_t compactColumns, uint16_t displayColumns);

#endif