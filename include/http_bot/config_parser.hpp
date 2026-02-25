// config_parser.hpp
// Loads and validates the JSON configuration file that tells the bot which URLs to fetch.
// Validation produces specific error messages (including array indices) to help users
// fix their config quickly.

#ifndef HTTP_BOT_CONFIG_PARSER_HPP
#define HTTP_BOT_CONFIG_PARSER_HPP

#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace http_bot {

/// A single URL entry from the config file.
struct RequestEntry {
    std::string name;
    std::string url;
};

/// Top-level bot configuration: the bot's identity and the list of URLs to crawl.
struct BotConfig {
    std::string bot_name;
    std::vector<RequestEntry> requests;
};

/// Static utility class for loading and validating JSON config files.
class ConfigParser {
public:
    /// Load and validate a config file from disk. Throws std::runtime_error on any problem.
    static BotConfig load(const std::string& file_path);

    /// Validate a parsed JSON object against the expected schema.
    /// Throws std::runtime_error with a descriptive message on validation failure.
    static void validate(const nlohmann::json& j);
};

}  // namespace http_bot

#endif  // HTTP_BOT_CONFIG_PARSER_HPP
