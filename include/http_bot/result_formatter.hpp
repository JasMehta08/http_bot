// result_formatter.hpp
// Formats HTTP response data for terminal display and JSON export.
// Uses ANSI color codes (when outputting to a TTY) to highlight status codes:
// green for success, yellow for redirects, red for errors.

#ifndef HTTP_BOT_RESULT_FORMATTER_HPP
#define HTTP_BOT_RESULT_FORMATTER_HPP

#include <string>
#include <utility>
#include <vector>

#include "http_client.hpp"

namespace http_bot {

/// Static utility class for presenting results to the user.
class ResultFormatter {
public:
    /// Print a single request result with color-coded status.
    static void print_result(const std::string& name, const HttpResponse& response);

    /// Print a summary table of all results with totals and averages.
    static void print_summary(const std::vector<std::pair<std::string, HttpResponse>>& results);

    /// Export results to a JSON file for programmatic consumption.
    static void save_json(const std::vector<std::pair<std::string, HttpResponse>>& results,
                          const std::string& output_path);

    /// Save each response body to a separate file in the given directory.
    /// Files are named after the request name (e.g., "Google.html").
    static void save_bodies(const std::vector<std::pair<std::string, HttpResponse>>& results,
                            const std::string& output_dir);
};

}  // namespace http_bot

#endif  // HTTP_BOT_RESULT_FORMATTER_HPP
