// config_parser.cpp
// Loads and validates the bot's JSON configuration file.
// Validation is deliberately strict and produces specific error messages so users
// can fix their config without guessing. Every field is checked individually, and
// array entries include their index in error messages.
//
// References:
// - nlohmann/json library: https://github.com/nlohmann/json
// - nlohmann/json parsing API: https://json.nlohmann.me/api/basic_json/parse/

#include "http_bot/config_parser.hpp"

#include <fstream>
#include <stdexcept>

namespace http_bot {

BotConfig ConfigParser::load(const std::string& file_path) {
    std::ifstream file(file_path);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot open config file: " + file_path);
    }

    nlohmann::json j;
    try {
        j = nlohmann::json::parse(file);
    } catch (const nlohmann::json::parse_error& e) {
        // Wrap the nlohmann error with our context for easier debugging
        throw std::runtime_error("JSON parse error in '" + file_path + "': " + e.what());
    }

    validate(j);

    BotConfig config;
    config.bot_name = j["bot_name"].get<std::string>();

    for (const auto& entry : j["requests"]) {
        RequestEntry req;
        req.name = entry["name"].get<std::string>();
        req.url = entry["url"].get<std::string>();
        config.requests.push_back(std::move(req));
    }

    return config;
}

void ConfigParser::validate(const nlohmann::json& j) {
    // Check top-level structure
    if (!j.contains("bot_name") || !j["bot_name"].is_string()) {
        throw std::runtime_error("Config is missing the 'bot_name' field (must be a string)");
    }
    if (j["bot_name"].get<std::string>().empty()) {
        throw std::runtime_error("Config 'bot_name' must not be empty");
    }

    if (!j.contains("requests") || !j["requests"].is_array()) {
        throw std::runtime_error("Config is missing the 'requests' field (must be an array)");
    }
    if (j["requests"].empty()) {
        throw std::runtime_error("Config 'requests' array must not be empty");
    }

    // Validate each request entry individually, including the array index in errors
    // so the user knows exactly which entry to fix
    for (size_t i = 0; i < j["requests"].size(); ++i) {
        const auto& entry = j["requests"][i];

        if (!entry.is_object()) {
            throw std::runtime_error("Request entry at index " + std::to_string(i) +
                                     " is not a JSON object");
        }
        if (!entry.contains("name") || !entry["name"].is_string()) {
            throw std::runtime_error("Request entry at index " + std::to_string(i) +
                                     " is missing the 'name' field");
        }
        if (entry["name"].get<std::string>().empty()) {
            throw std::runtime_error("Request entry at index " + std::to_string(i) +
                                     " has an empty 'name' field");
        }
        if (!entry.contains("url") || !entry["url"].is_string()) {
            throw std::runtime_error("Request entry at index " + std::to_string(i) +
                                     " is missing the 'url' field");
        }
        if (entry["url"].get<std::string>().empty()) {
            throw std::runtime_error("Request entry at index " + std::to_string(i) +
                                     " has an empty 'url' field");
        }

        // URLs must use HTTP or HTTPS -- no file://, ftp://, etc.
        const std::string& url = entry["url"].get_ref<const std::string&>();
        if (url.substr(0, 7) != "http://" && url.substr(0, 8) != "https://") {
            throw std::runtime_error("Request entry at index " + std::to_string(i) +
                                     " has a URL without http:// or https:// scheme: " + url);
        }
    }
}

}  // namespace http_bot
