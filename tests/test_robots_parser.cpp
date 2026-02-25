// test_robots_parser.cpp
// Unit tests for the RobotsParser class.
// All tests are pure-unit (no network access) -- we feed robots.txt content directly as strings.
// Covers: basic disallow, allow override, wildcard+anchor patterns, bot-specific rules,
// empty/malformed input edge cases.

#include <gtest/gtest.h>

#include "http_bot/robots_parser.hpp"

using http_bot::RobotsParser;

// --- Test 1: Basic Disallow blocks matching path ---
TEST(RobotsParser, BasicDisallowBlocksPath) {
    RobotsParser parser;
    parser.parse(
        "User-agent: *\n"
        "Disallow: /private/\n");

    EXPECT_FALSE(parser.is_allowed("/private/", "TestBot"));
    EXPECT_FALSE(parser.is_allowed("/private/secret.html", "TestBot"));
}

// --- Test 2: Unmatched path is allowed ---
TEST(RobotsParser, UnmatchedPathIsAllowed) {
    RobotsParser parser;
    parser.parse(
        "User-agent: *\n"
        "Disallow: /private/\n");

    EXPECT_TRUE(parser.is_allowed("/", "TestBot"));
    EXPECT_TRUE(parser.is_allowed("/public/page.html", "TestBot"));
}

// --- Test 3: Allow overrides Disallow when more specific (longer match) ---
// Per Google's spec, the longest matching pattern wins.
TEST(RobotsParser, AllowOverridesDisallowWhenMoreSpecific) {
    RobotsParser parser;
    parser.parse(
        "User-agent: *\n"
        "Disallow: /docs/\n"
        "Allow: /docs/public/\n");

    // /docs/public/ matches both rules, but Allow is longer -> allowed
    EXPECT_TRUE(parser.is_allowed("/docs/public/readme.html", "TestBot"));
    // /docs/secret/ only matches Disallow -> blocked
    EXPECT_FALSE(parser.is_allowed("/docs/secret/", "TestBot"));
}

// --- Test 4: Wildcard *.pdf$ blocks .pdf but not .pdf?v=1 ---
// The $ anchor means the pattern must match the END of the URL.
TEST(RobotsParser, WildcardAndAnchorPattern) {
    RobotsParser parser;
    parser.parse(
        "User-agent: *\n"
        "Disallow: /*.pdf$\n");

    EXPECT_FALSE(parser.is_allowed("/docs/report.pdf", "TestBot"));
    // The $ anchor means this should NOT match when there are query params
    EXPECT_TRUE(parser.is_allowed("/docs/report.pdf?v=1", "TestBot"));
}

// --- Test 5: Bot-specific rules take precedence over wildcard * ---
TEST(RobotsParser, BotSpecificRulesTakePrecedence) {
    RobotsParser parser;
    parser.parse(
        "User-agent: *\n"
        "Disallow: /\n"
        "\n"
        "User-agent: goodbot\n"
        "Disallow:\n");

    // The wildcard rule blocks everything, but goodbot has an empty Disallow (allow all)
    EXPECT_TRUE(parser.is_allowed("/anything", "goodbot"));
    // Other bots are blocked by the wildcard rule
    EXPECT_FALSE(parser.is_allowed("/anything", "badbot"));
}

// --- Test 6: Empty Disallow means allow everything ---
TEST(RobotsParser, EmptyDisallowAllowsEverything) {
    RobotsParser parser;
    parser.parse(
        "User-agent: *\n"
        "Disallow:\n");

    EXPECT_TRUE(parser.is_allowed("/", "TestBot"));
    EXPECT_TRUE(parser.is_allowed("/anything/at/all", "TestBot"));
}

// --- Test 7: Malformed input does not crash ---
TEST(RobotsParser, MalformedInputDoesNotCrash) {
    RobotsParser parser;

    // Various malformed inputs should be handled gracefully
    EXPECT_NO_THROW(parser.parse("this is not valid robots.txt content\n::::\n\n"));
    EXPECT_NO_THROW(parser.parse("User-agent:\nDisallow\nAllow\n"));
    EXPECT_NO_THROW(parser.parse("::::\n\nUser-agent\n"));

    // After malformed input, default should be to allow
    EXPECT_TRUE(parser.is_allowed("/", "TestBot"));
}

// --- Test 8: Empty input allows all paths ---
TEST(RobotsParser, EmptyInputAllowsAll) {
    RobotsParser parser;
    parser.parse("");

    EXPECT_TRUE(parser.is_allowed("/", "TestBot"));
    EXPECT_TRUE(parser.is_allowed("/any/path", "TestBot"));
}
