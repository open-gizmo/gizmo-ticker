#include <string.h>
#include <unity.h>

#include "api/market_error.h"

namespace {
	constexpr size_t MESSAGE_SIZE = 250; // Like BUF_SIZE of the firmware

	// Check that the message of a failed fetch has a text in it
	void assertMessageContains(const char *expected, int resultCode) {
		char message[MESSAGE_SIZE];
		buildMarketErrorMessage(message, sizeof(message), resultCode);
		TEST_ASSERT_NOT_NULL_MESSAGE(strstr(message, expected), message);
	}
}

// Nothing to prepare before each test
void setUp() {}

// Nothing to clean up after each test
void tearDown() {}

// Every failure used to read "Error while calling the API", so a mistyped key looked like an outage
void test_names_a_wrong_api_key() {
	assertMessageContains("refused the API key (error 401)", 401);
	assertMessageContains("refused the API key (error 403)", 403);
}

// The other reasons have their own words too
void test_names_the_other_reasons() {
	assertMessageContains("Too many requests", 429);
	assertMessageContains("Can't reach CoinGecko", -1); // Connection refused (also no DNS, or no internet)
	assertMessageContains("Can't reach CoinGecko", -11); // Read timeout
	assertMessageContains("Can't read the answer", MARKET_ERROR_UNREADABLE_ANSWER);
	assertMessageContains("error 503", 503);
}

// A refused request is refused again if it is repeated soon, the other failures may pass
void test_tells_refusals_from_other_failures() {
	TEST_ASSERT_TRUE(isMarketRequestRefused(401));
	TEST_ASSERT_TRUE(isMarketRequestRefused(403));
	TEST_ASSERT_TRUE(isMarketRequestRefused(429));
	TEST_ASSERT_FALSE(isMarketRequestRefused(503));
	TEST_ASSERT_FALSE(isMarketRequestRefused(-1));
	TEST_ASSERT_FALSE(isMarketRequestRefused(MARKET_ERROR_UNREADABLE_ANSWER));
}

// A message longer than its buffer is cut, never written past the end
void test_long_message_is_cut() {
	char message[10];
	buildMarketErrorMessage(message, sizeof(message), 401);
	TEST_ASSERT_EQUAL_STRING("CoinGecko", message);
}

// Run all the market error tests
int main() {
	UNITY_BEGIN();
	RUN_TEST(test_names_a_wrong_api_key);
	RUN_TEST(test_names_the_other_reasons);
	RUN_TEST(test_tells_refusals_from_other_failures);
	RUN_TEST(test_long_message_is_cut);
	return UNITY_END();
}