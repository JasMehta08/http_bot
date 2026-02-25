// robots_parser.hpp
// Parses robots.txt content and determines whether a given URL path is crawlable.
// Follows the Google robots.txt specification: longest matching pattern wins when
// both Allow and Disallow match the same path.
//
// References:
// - Google robots.txt specification:
//   https://developers.google.com/search/docs/crawling-indexing/robots/robots_txt
// - RFC 9309 (Robots Exclusion Protocol):
//   https://www.rfc-editor.org/rfc/rfc9309

#ifndef HTTP_BOT_ROBOTS_PARSER_HPP
#define HTTP_BOT_ROBOTS_PARSER_HPP

#include <string>
#include <vector>

namespace http_bot {

/// A single rule block from robots.txt: one or more User-agent lines followed
/// by Allow/Disallow directives.
struct RobotsRule {
    std::string user_agent;
    std::vector<std::string> disallow;
    std::vector<std::string> allow;
};

/// Stateful parser for robots.txt content.
/// Usage: parse() the content once, then call is_allowed() for each path.
class RobotsParser {
public:
    /// Parse the full text of a robots.txt file into internal rule structures.
    void parse(const std::string& robots_txt_content);

    /// Check whether the given path is allowed for the specified user agent.
    /// Returns true if access is permitted (default when no rules match).
    bool is_allowed(const std::string& path, const std::string& user_agent) const;

private:
    std::vector<RobotsRule> rules_;

    /// Match a robots.txt pattern (supporting * wildcard and $ end-anchor) against a path.
    static bool pattern_matches(const std::string& pattern, const std::string& path);
};

}  // namespace http_bot

#endif  // HTTP_BOT_ROBOTS_PARSER_HPP
