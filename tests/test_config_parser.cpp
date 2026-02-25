// test_config_parser.cpp
// Unit tests for the ConfigParser class.
// All tests are pure-unit (no network access) - using temporary files with known content.
// Covers: valid parsing, missing fields, empty arrays, bad schemes, malformed JSON.

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <unistd.h>

#include <gtest/gtest.h>

#include "http_bot/config_parser.hpp"

using http_bot::ConfigParser;

namespace {

/// Helper: write content to a temporary file and return its path.
/// Uses mkstemp for safety (tmpnam is deprecated on macOS/Linux).
class TempFile {
public:
    explicit TempFile(const std::string& content) {
        // Create a temporary file using mkstemp (writes a real file descriptor)
        std::string tmpl = std::string(std::getenv("TMPDIR") ? std::getenv("TMPDIR") : "/tmp")
                           + "/http_bot_test_XXXXXX";
        // mkstemp modifies the template in-place and returns an open fd
        int fd = mkstemp(&tmpl[0]);
        if (fd == -1) {
            throw std::runtime_error("mkstemp failed");
        }
        close(fd);
        path_ = tmpl;
        std::ofstream f(path_);
        f << content;
    }

    ~TempFile() { std::remove(path_.c_str()); }

    const std::string& path() const { return path_; }

private:
    std::string path_;
};

}  // namespace

// --- Test 1: Valid JSON parses correctly ---
TEST(ConfigParser, ValidJsonParsesCorrectly) {
    TempFile file(R"({
        "bot_name": "TestBot/1.0",
        "requests": [
            { "name": "Example", "url": "https://example.com" },
            { "name": "Test", "url": "http://test.org" }
        ]
    })");

    auto config = ConfigParser::load(file.path());

    EXPECT_EQ(config.bot_name, "TestBot/1.0");
    ASSERT_EQ(config.requests.size(), 2u);
    EXPECT_EQ(config.requests[0].name, "Example");
    EXPECT_EQ(config.requests[0].url, "https://example.com");
    EXPECT_EQ(config.requests[1].name, "Test");
    EXPECT_EQ(config.requests[1].url, "http://test.org");
}

// --- Test 2: Missing bot_name throws with descriptive message ---
TEST(ConfigParser, MissingBotNameThrows) {
    TempFile file(R"({
        "requests": [
            { "name": "Example", "url": "https://example.com" }
        ]
    })");

    try {
        ConfigParser::load(file.path());
        FAIL() << "Expected std::runtime_error";
    } catch (const std::runtime_error& e) {
        EXPECT_NE(std::string(e.what()).find("bot_name"), std::string::npos)
            << "Error message should mention 'bot_name': " << e.what();
    }
}

// --- Test 3: Missing url in entry throws identifying the index ---
TEST(ConfigParser, MissingUrlThrowsWithIndex) {
    TempFile file(R"({
        "bot_name": "TestBot",
        "requests": [
            { "name": "Good", "url": "https://example.com" },
            { "name": "Bad" }
        ]
    })");

    try {
        ConfigParser::load(file.path());
        FAIL() << "Expected std::runtime_error";
    } catch (const std::runtime_error& e) {
        std::string msg = e.what();
        // The error should identify index 1 as the problematic entry
        EXPECT_NE(msg.find("index 1"), std::string::npos)
            << "Error should mention index 1: " << msg;
        EXPECT_NE(msg.find("url"), std::string::npos)
            << "Error should mention 'url': " << msg;
    }
}

// --- Test 4: Empty requests array throws ---
TEST(ConfigParser, EmptyRequestsArrayThrows) {
    TempFile file(R"({
        "bot_name": "TestBot",
        "requests": []
    })");

    EXPECT_THROW(ConfigParser::load(file.path()), std::runtime_error);
}

// --- Test 5: URL without http/https scheme throws ---
TEST(ConfigParser, UrlWithoutSchemeThrows) {
    TempFile file(R"({
        "bot_name": "TestBot",
        "requests": [
            { "name": "Bad", "url": "ftp://files.example.com" }
        ]
    })");

    try {
        ConfigParser::load(file.path());
        FAIL() << "Expected std::runtime_error";
    } catch (const std::runtime_error& e) {
        std::string msg = e.what();
        EXPECT_NE(msg.find("http"), std::string::npos)
            << "Error should mention http/https requirement: " << msg;
    }
}

// --- Test 6: Malformed JSON syntax throws with context ---
TEST(ConfigParser, MalformedJsonThrows) {
    TempFile file("{ this is not valid json }}}");

    try {
        ConfigParser::load(file.path());
        FAIL() << "Expected std::runtime_error";
    } catch (const std::runtime_error& e) {
        std::string msg = e.what();
        // Should include the file path for context
        EXPECT_NE(msg.find("parse error"), std::string::npos)
            << "Error should mention parse error: " << msg;
    }
}
