#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "matrix/price_message.h"

namespace {
	constexpr uint16_t COLUMNS_4_MODULES = 32;
	constexpr uint16_t COLUMNS_8_MODULES = 64;
	constexpr uint16_t COLUMNS_12_MODULES = 96;

	// Format a number like the firmware does with the US format (1,234.56)
	void formatNumber(double value, int decimals, char *output, size_t outputSize) {
		char digits[32];
		snprintf(digits, sizeof(digits), "%.*f", decimals, value);
		const size_t integerLength = strcspn(digits, ".");

		// Copy the digits, with a comma before every group of three
		size_t length = 0;
		for (size_t index = 0; digits[index] != '\0' && length + 2 < outputSize; index++) {
			if (index > 0 && index < integerLength && (integerLength - index) % 3 == 0) {
				output[length++] = ',';
			}
			output[length++] = digits[index];
		}
		output[length] = '\0';
	}

	// Measure a text like the display does, with the widths of its font (one empty column between two characters)
	uint16_t measureText(const char *text) {
		uint16_t columns = 0;
		for (const char *character = text; *character != '\0'; character++) {
			const uint16_t width = *character == '1' ? 3 : strchr(".,", *character) != nullptr ? 2 : 5;
			columns += width + (character == text ? 0 : 1);
		}
		return columns;
	}

	// Check the price a display rests on
	void assertHeldPrice(const char *expected, double price, int priceDecimals, uint16_t displayColumns) {
		char text[32];
		TEST_ASSERT_TRUE(buildHeldPriceText(text, sizeof(text), price, priceDecimals, displayColumns, formatNumber, measureText));
		TEST_ASSERT_EQUAL_STRING(expected, text);
	}
}

// Nothing to prepare before each test
void setUp() {}

// Nothing to clean up after each test
void tearDown() {}

// The full text keeps the look it always had
void test_full_text() {
	char text[64];
	buildFullPriceText(text, sizeof(text), "BTC", "98,765.43", "-1.23");
	TEST_ASSERT_EQUAL_STRING(" BTC $ 98,765.43  (-1.23%)", text);
}

// The compact text drops the padding and the brackets
void test_compact_text() {
	char text[64];
	buildCompactPriceText(text, sizeof(text), "BTC", "98,765", "-1.2");
	TEST_ASSERT_EQUAL_STRING("BTC $98,765 -1.2%", text);
}

// A text longer than its buffer is cut, never written past the end
void test_long_text_is_cut() {
	char text[8];
	buildCompactPriceText(text, sizeof(text), "BTC", "98,765", "-1.2");
	TEST_ASSERT_EQUAL_STRING("BTC $98", text);
}

// Only large prices lose their decimals
void test_decimals_dropped_from_a_thousand_up() {
	TEST_ASSERT_TRUE(isPriceShownWhole(98765.43));
	TEST_ASSERT_TRUE(isPriceShownWhole(1000));
	TEST_ASSERT_FALSE(isPriceShownWhole(999.99));
	TEST_ASSERT_FALSE(isPriceShownWhole(0.08123));
}

// The compact text shows up only when it is the one that fits
void test_compact_only_when_it_makes_the_text_fit() {
	TEST_ASSERT_TRUE(shouldUseCompactPrice(124, 86, COLUMNS_12_MODULES));
	TEST_ASSERT_TRUE(shouldUseCompactPrice(97, 96, COLUMNS_12_MODULES));
	TEST_ASSERT_FALSE(shouldUseCompactPrice(96, 80, COLUMNS_12_MODULES)); // The full text fits
	TEST_ASSERT_FALSE(shouldUseCompactPrice(124, 97, COLUMNS_12_MODULES)); // Neither fits
	TEST_ASSERT_FALSE(shouldUseCompactPrice(124, 86, COLUMNS_4_MODULES)); // The 4-module display keeps the full text
}

// During its pause, a 4-module display used to rest on the end of the text ("-1.23%)"): now it rests on a price that fits
void test_held_price_on_4_modules() {
	assertHeldPrice("98,765", 98765.43, 2, COLUMNS_4_MODULES);
	assertHeldPrice("$1,234", 1234.4, 2, COLUMNS_4_MODULES);
	assertHeldPrice("999.99", 999.99, 2, COLUMNS_4_MODULES);
	assertHeldPrice("$12.34", 12.34, 2, COLUMNS_4_MODULES);
	assertHeldPrice("0.1234", 0.1234, 4, COLUMNS_4_MODULES);
	assertHeldPrice("0.0236", 0.02358, 5, COLUMNS_4_MODULES);
	assertHeldPrice("0.0002", 0.00017123, 7, COLUMNS_4_MODULES);
}

// Six digits are too wide for 4 modules, so the thousands become a K
void test_held_price_in_thousands() {
	assertHeldPrice("125.4K", 125432.1, 2, COLUMNS_4_MODULES);
	assertHeldPrice("999.9K", 999949, 2, COLUMNS_4_MODULES);
	assertHeldPrice("1,250K", 1250000, 2, COLUMNS_4_MODULES);
}

// A wider display has room for the cents and the dollar sign
void test_held_price_on_8_modules() {
	assertHeldPrice("$98,765.43", 98765.43, 2, COLUMNS_8_MODULES);
	assertHeldPrice("$125,432.10", 125432.1, 2, COLUMNS_8_MODULES);
	assertHeldPrice("$0.02358", 0.02358, 5, COLUMNS_8_MODULES);
}

// A price that can't fit at all is never rounded to zero: the caller keeps the full text
void test_no_held_price_when_none_fits() {
	char text[32];
	TEST_ASSERT_FALSE(buildHeldPriceText(text, sizeof(text), 0.00001234, 8, COLUMNS_4_MODULES, formatNumber, measureText));
}

// Run the tests
int main() {
	UNITY_BEGIN();
	RUN_TEST(test_full_text);
	RUN_TEST(test_compact_text);
	RUN_TEST(test_long_text_is_cut);
	RUN_TEST(test_decimals_dropped_from_a_thousand_up);
	RUN_TEST(test_compact_only_when_it_makes_the_text_fit);
	RUN_TEST(test_held_price_on_4_modules);
	RUN_TEST(test_held_price_in_thousands);
	RUN_TEST(test_held_price_on_8_modules);
	RUN_TEST(test_no_held_price_when_none_fits);
	return UNITY_END();
}
