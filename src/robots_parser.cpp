// robots_parser.cpp
// Implements robots.txt parsing following the Google robots.txt specification.
// Key rules:
// - Longest matching pattern wins (specificity over order)
// - User-agent matching is case-insensitive; paths are case-sensitive
// - Supports * (wildcard) and $ (end-of-URL anchor) in patterns
// - Default policy: allow if no rule matches
//
// References:
// - Google robots.txt specification:
//   https://developers.google.com/search/docs/crawling-indexing/robots/robots_txt
// - Pattern matching (wildcard *, end-anchor $):
//   https://developers.google.com/search/docs/crawling-indexing/robots/robots_txt#url-matching-based-on-path-values

#include "http_bot/robots_parser.hpp"

#include <algorithm>
#include <sstream>

namespace http_bot {

// --- Pattern matching ---
// Supports robots.txt patterns with * (matches any sequence of characters) and
// $ (anchors to end of URL). Without $, the pattern is a prefix match.
bool RobotsParser::pattern_matches(const std::string& pattern, const std::string& path) {
    // An empty pattern matches nothing (empty Disallow means "allow all")
    if (pattern.empty()) {
        return false;
    }

    // Check for end-of-URL anchor
    bool anchor_end = (!pattern.empty() && pattern.back() == '$');
    std::string pat = anchor_end ? pattern.substr(0, pattern.size() - 1) : pattern;

    // Dynamic-programming approach to wildcard matching:
    // dp[j] means "the pattern up to position j matches some prefix of the path so far"
    size_t pat_len = pat.size();
    size_t path_len = path.size();

    // dp[j] = true if pattern[0..j-1] matches path[0..i-1]
    std::vector<bool> dp(pat_len + 1, false);
    dp[0] = true;

    // Handle leading wildcards in the pattern
    for (size_t j = 1; j <= pat_len; ++j) {
        if (pat[j - 1] == '*') {
            dp[j] = dp[j - 1];
        } else {
            break;
        }
    }

    for (size_t i = 1; i <= path_len; ++i) {
        std::vector<bool> new_dp(pat_len + 1, false);
        // new_dp[0] is false: empty pattern doesn't match non-empty path prefix
        for (size_t j = 1; j <= pat_len; ++j) {
            if (pat[j - 1] == '*') {
                // '*' can match zero characters (new_dp[j-1]) or consume current path char (dp[j])
                new_dp[j] = new_dp[j - 1] || dp[j];
            } else if (pat[j - 1] == path[i - 1]) {
                new_dp[j] = dp[j - 1];
            }
            // else new_dp[j] stays false
        }
        dp = std::move(new_dp);
    }

    if (anchor_end) {
        // With $, the entire path must match the entire pattern
        return dp[pat_len];
    }

    // Without $ anchor, robots.txt uses prefix semantics: the pattern matches if it
    // matches any prefix of the path. For example, "/foo" matches "/foobar".
    // We re-run the DP and check at each path position whether the full pattern has
    // been consumed -- if so, the pattern is a prefix match.
    std::vector<bool> dp2(pat_len + 1, false);
    dp2[0] = true;
    for (size_t j = 1; j <= pat_len; ++j) {
        if (pat[j - 1] == '*') {
            dp2[j] = dp2[j - 1];
        } else {
            break;
        }
    }

    // If pattern already fully matched (all wildcards or empty), it matches any path
    if (dp2[pat_len]) {
        return true;
    }

    for (size_t i = 1; i <= path_len; ++i) {
        std::vector<bool> new_dp2(pat_len + 1, false);
        for (size_t j = 1; j <= pat_len; ++j) {
            if (pat[j - 1] == '*') {
                new_dp2[j] = new_dp2[j - 1] || dp2[j];
            } else if (pat[j - 1] == path[i - 1]) {
                new_dp2[j] = dp2[j - 1];
            }
        }
        dp2 = std::move(new_dp2);

        // Without anchor, the pattern matches if the full pattern has been consumed
        if (dp2[pat_len]) {
            return true;
        }
    }

    return false;
}

// --- Parsing ---

void RobotsParser::parse(const std::string& robots_txt_content) {
    rules_.clear();
    std::istringstream stream(robots_txt_content);
    std::string line;

    RobotsRule current_rule;
    bool in_rule_block = false;

    while (std::getline(stream, line)) {
        // Strip comments (everything after #)
        auto comment_pos = line.find('#');
        if (comment_pos != std::string::npos) {
            line = line.substr(0, comment_pos);
        }

        // Trim leading and trailing whitespace
        auto start = line.find_first_not_of(" \t\r\n");
        if (start == std::string::npos) {
            // Blank line ends the current rule block
            if (in_rule_block && !current_rule.user_agent.empty()) {
                rules_.push_back(current_rule);
                current_rule = RobotsRule{};
                in_rule_block = false;
            }
            continue;
        }
        line = line.substr(start);
        auto end = line.find_last_not_of(" \t\r\n");
        if (end != std::string::npos) {
            line = line.substr(0, end + 1);
        }

        // Split on first colon to get field name and value
        auto colon_pos = line.find(':');
        if (colon_pos == std::string::npos) {
            continue;  // Malformed line, skip
        }

        std::string field = line.substr(0, colon_pos);
        std::string value = line.substr(colon_pos + 1);

        // Trim whitespace from field and value
        auto fs = field.find_first_not_of(" \t");
        auto fe = field.find_last_not_of(" \t");
        if (fs != std::string::npos) {
            field = field.substr(fs, fe - fs + 1);
        }
        auto vs = value.find_first_not_of(" \t");
        auto ve = value.find_last_not_of(" \t");
        if (vs != std::string::npos) {
            value = value.substr(vs, ve - vs + 1);
        } else {
            value.clear();
        }

        // Field names are case-insensitive per the spec
        std::transform(field.begin(), field.end(), field.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

        if (field == "user-agent") {
            // A new User-agent line starts a new block (or continues a group)
            if (in_rule_block && !current_rule.user_agent.empty() &&
                (!current_rule.disallow.empty() || !current_rule.allow.empty())) {
                // Save the previous rule and start fresh
                rules_.push_back(current_rule);
                current_rule = RobotsRule{};
            }
            // Lowercase the user-agent value for case-insensitive matching later
            std::transform(value.begin(), value.end(), value.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            current_rule.user_agent = value;
            in_rule_block = true;
        } else if (field == "disallow" && in_rule_block) {
            if (!value.empty()) {
                current_rule.disallow.push_back(value);
            }
        } else if (field == "allow" && in_rule_block) {
            if (!value.empty()) {
                current_rule.allow.push_back(value);
            }
        }
        // Ignore other directives (Crawl-delay, Sitemap, etc.) -- not needed for this bot
    }

    // Don't forget the last rule block if the file doesn't end with a blank line
    if (in_rule_block && !current_rule.user_agent.empty()) {
        rules_.push_back(current_rule);
    }
}

// --- Access checking ---

bool RobotsParser::is_allowed(const std::string& path, const std::string& user_agent) const {
    // Lowercase the user agent for case-insensitive matching
    std::string ua_lower = user_agent;
    std::transform(ua_lower.begin(), ua_lower.end(), ua_lower.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

    // First, look for a rule that specifically matches our user-agent.
    // If none found, fall back to the wildcard (*) rule.
    const RobotsRule* best_rule = nullptr;

    for (const auto& rule : rules_) {
        if (rule.user_agent == ua_lower) {
            best_rule = &rule;
            break;  // Exact match takes priority
        }
    }

    if (!best_rule) {
        // Check if our user agent is a substring match (e.g. "cernbot" matches "CERNBot/1.0")
        for (const auto& rule : rules_) {
            if (rule.user_agent != "*" && ua_lower.find(rule.user_agent) != std::string::npos) {
                best_rule = &rule;
                break;
            }
        }
    }

    if (!best_rule) {
        for (const auto& rule : rules_) {
            if (rule.user_agent == "*") {
                best_rule = &rule;
                break;
            }
        }
    }

    // No applicable rule means access is allowed by default
    if (!best_rule) {
        return true;
    }

    // Google spec: the longest matching pattern wins.
    // Check all Allow and Disallow patterns, and use the longest match to decide.
    size_t longest_allow = 0;
    size_t longest_disallow = 0;

    for (const auto& pattern : best_rule->allow) {
        if (pattern_matches(pattern, path) && pattern.size() > longest_allow) {
            longest_allow = pattern.size();
        }
    }

    for (const auto& pattern : best_rule->disallow) {
        if (pattern_matches(pattern, path) && pattern.size() > longest_disallow) {
            longest_disallow = pattern.size();
        }
    }

    if (longest_allow == 0 && longest_disallow == 0) {
        return true;  // No patterns matched, default is allow
    }

    // Longest match wins; if tied, Allow takes precedence (Google convention)
    return longest_allow >= longest_disallow;
}

}  // namespace http_bot
