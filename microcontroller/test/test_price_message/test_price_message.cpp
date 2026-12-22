#include <unity.h>

#include "matrix/price_message.h"

namespace {
	constexpr uint16_t COLUMNS_4_MODULES = 32;
	constexpr uint16_t COLUMNS_12_MODULES = 96;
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

// Run the tests
int main() {
	UNITY_BEGIN();
	RUN_TEST(test_full_text);
	RUN_TEST(test_compact_text);
	RUN_TEST(test_long_text_is_cut);
	RUN_TEST(test_decimals_dropped_from_a_thousand_up);
	RUN_TEST(test_compact_only_when_it_makes_the_text_fit);
	return UNITY_END();
}
