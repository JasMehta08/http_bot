// result_formatter.cpp
// Formats and displays HTTP response results for both terminal and JSON output.
// Uses ANSI escape codes for colored terminal output (only when stdout is a TTY),
// and nlohmann::json for structured file output.
// Also saves raw HTML response bodies to individual files for inspection.
//
// References:
// - ANSI escape codes (SGR parameters): https://en.wikipedia.org/wiki/ANSI_escape_code#SGR
// - isatty(3) for TTY detection: https://man7.org/linux/man-pages/man3/isatty.3.html

#include "http_bot/result_formatter.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>

#ifdef _WIN32
#include <io.h>
#define IS_TTY _isatty(_fileno(stdout))
#else
#include <unistd.h>
#define IS_TTY isatty(STDOUT_FILENO)
#endif

#include <nlohmann/json.hpp>

namespace http_bot {

namespace {

// ANSI color codes for status-code highlighting.
// Only used when output is a real terminal (not piped or redirected).
const char* color_for_status(long status_code) {
    if (status_code >= 200 && status_code < 300) return "\033[32m";  // green  = success
    if (status_code >= 300 && status_code < 400) return "\033[33m";  // yellow = redirect
    return "\033[31m";                                                // red    = error
}

const char* reset_color() { return "\033[0m"; }

}  // namespace

void ResultFormatter::print_result(const std::string& name, const HttpResponse& response) {
    bool use_color = IS_TTY;

    std::cout << "\n--- " << name << " ---\n";

    if (!response.success && !response.error_message.empty()) {
        if (use_color) std::cout << "\033[31m";
        std::cout << "  Error: " << response.error_message << "\n";
        if (use_color) std::cout << reset_color();
        return;
    }

    if (use_color) std::cout << color_for_status(response.status_code);
    std::cout << "  Status:  " << response.status_code << "\n";
    if (use_color) std::cout << reset_color();

    std::cout << "  URL:     " << response.effective_url << "\n"
              << "  Body:    " << response.body.size() << " bytes\n"
              << "  Time:    " << std::fixed << std::setprecision(1)
              << response.total_time_ms << " ms"
              << " (DNS: " << response.dns_time_ms << " ms"
              << ", Connect: " << response.connect_time_ms << " ms)\n";
}

void ResultFormatter::print_summary(
    const std::vector<std::pair<std::string, HttpResponse>>& results) {
    bool use_color = IS_TTY;

    std::cout << "\n"
              << std::string(78, '=') << "\n"
              << "  SUMMARY\n"
              << std::string(78, '=') << "\n";

    // Table header
    std::cout << std::left << std::setw(20) << "  Name" << std::right << std::setw(10) << "Status"
              << std::setw(15) << "Size (bytes)" << std::setw(15) << "Time (ms)"
              << std::setw(10) << "OK?" << "\n"
              << "  " << std::string(68, '-') << "\n";

    int success_count = 0;
    double total_time = 0.0;
    size_t total_bytes = 0;

    for (const auto& [name, resp] : results) {
        std::cout << "  " << std::left << std::setw(18) << name;

        if (use_color) std::cout << color_for_status(resp.status_code);
        std::cout << std::right << std::setw(10) << resp.status_code;
        if (use_color) std::cout << reset_color();

        std::cout << std::setw(15) << resp.body.size() << std::setw(15) << std::fixed
                  << std::setprecision(1) << resp.total_time_ms << std::setw(10)
                  << (resp.success ? "yes" : "NO") << "\n";

        if (resp.success) ++success_count;
        total_time += resp.total_time_ms;
        total_bytes += resp.body.size();
    }

    auto count = results.size();
    std::cout << "  " << std::string(68, '-') << "\n"
              << "  " << success_count << "/" << count << " succeeded"
              << "  |  Total: " << total_bytes << " bytes"
              << "  |  Avg time: " << std::fixed << std::setprecision(1)
              << (count > 0 ? total_time / static_cast<double>(count) : 0.0) << " ms\n"
              << std::string(78, '=') << "\n";
}

void ResultFormatter::save_json(
    const std::vector<std::pair<std::string, HttpResponse>>& results,
    const std::string& output_path) {
    nlohmann::json output = nlohmann::json::array();

    for (const auto& [name, resp] : results) {
        output.push_back({{"name", name},
                          {"status_code", resp.status_code},
                          {"body_size_bytes", resp.body.size()},
                          {"time_ms", resp.total_time_ms},
                          {"success", resp.success},
                          {"effective_url", resp.effective_url},
                          {"error_message", resp.error_message}});
    }

    std::ofstream file(output_path);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot open output file: " + output_path);
    }

    // Pretty-print with 2-space indent for human readability
    file << output.dump(2) << "\n";
    std::cout << "\nResults saved to " << output_path << "\n";
}

void ResultFormatter::save_bodies(
    const std::vector<std::pair<std::string, HttpResponse>>& results,
    const std::string& output_dir) {
    // Create the output directory (and parents) if it doesn't exist
    std::filesystem::create_directories(output_dir);

    int saved = 0;
    for (const auto& [name, resp] : results) {
        if (!resp.success || resp.body.empty()) {
            continue;  // Skip failed or empty responses
        }

        // Sanitize the request name into a safe filename:
        // replace anything that isn't alphanumeric, dash, or underscore with '_'
        std::string filename = name;
        for (char& c : filename) {
            if (!std::isalnum(static_cast<unsigned char>(c)) && c != '-' && c != '_') {
                c = '_';
            }
        }
        filename += ".html";

        std::string filepath = output_dir + "/" + filename;
        std::ofstream file(filepath, std::ios::binary);
        if (!file.is_open()) {
            std::cerr << "Warning: cannot write " << filepath << "\n";
            continue;
        }
        file.write(resp.body.data(), static_cast<std::streamsize>(resp.body.size()));
        ++saved;
    }

    std::cout << "\n" << saved << " response bodies saved to " << output_dir << "/\n";
}

}  // namespace http_bot
