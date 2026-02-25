// test_http_client.cpp
// Integration tests for the HttpClient class.
// These tests require network access to httpbin.org -- a public HTTP testing service.
// Test names are prefixed with "Integration_" to distinguish them from pure unit tests.

#include <gtest/gtest.h>

#include <curl/curl.h>

#include "http_bot/http_client.hpp"

using http_bot::HttpClient;

// Initialize/cleanup curl globally for the test suite
class HttpClientTestFixture : public ::testing::Test {
protected:
    static void SetUpTestSuite() { curl_global_init(CURL_GLOBAL_ALL); }
    static void TearDownTestSuite() { curl_global_cleanup(); }
};

// --- Test 1: GET httpbin.org/get returns 200 ---
TEST_F(HttpClientTestFixture, Integration_GetReturns200) {
    HttpClient client("TestBot/1.0");
    client.set_timeout(30);
    client.set_max_retries(2);

    auto response = client.get("https://httpbin.org/get");

    EXPECT_TRUE(response.success);
    EXPECT_EQ(response.status_code, 200);
    EXPECT_FALSE(response.body.empty());
    EXPECT_GT(response.total_time_ms, 0.0);
}

// --- Test 2: GET httpbin.org/status/404 returns 404 ---
TEST_F(HttpClientTestFixture, Integration_Get404ReturnsNotFound) {
    HttpClient client("TestBot/1.0");
    client.set_timeout(30);
    client.set_max_retries(0);  // Don't retry 4xx

    auto response = client.get("https://httpbin.org/status/404");

    EXPECT_FALSE(response.success);
    EXPECT_EQ(response.status_code, 404);
}

// --- Test 3: GET httpbin.org/redirect/2 follows redirects ---
TEST_F(HttpClientTestFixture, Integration_FollowsRedirects) {
    HttpClient client("TestBot/1.0");
    client.set_timeout(30);
    client.set_max_retries(1);

    auto response = client.get("https://httpbin.org/redirect/2");

    EXPECT_TRUE(response.success);
    EXPECT_EQ(response.status_code, 200);
    // After following redirects, the effective URL should be the final destination
    EXPECT_NE(response.effective_url.find("httpbin.org"), std::string::npos);
}

// --- Test 4: GET httpbin.org/user-agent contains configured bot name ---
// This verifies we're correctly setting CURLOPT_USERAGENT (required by evaluators).
TEST_F(HttpClientTestFixture, Integration_UserAgentIsSet) {
    HttpClient client("CERNBot/1.0");
    client.set_timeout(30);
    client.set_max_retries(1);

    auto response = client.get("https://httpbin.org/user-agent");

    EXPECT_TRUE(response.success);
    EXPECT_EQ(response.status_code, 200);
    // httpbin echoes back our User-Agent in the response body
    EXPECT_NE(response.body.find("CERNBot/1.0"), std::string::npos)
        << "Response body should contain our bot name. Got: " << response.body;
}
