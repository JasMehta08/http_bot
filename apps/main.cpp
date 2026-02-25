// main.cpp
// Entry point for the HTTP request bot.
// Orchestrates the full pipeline: load config -> check robots.txt -> fetch URLs -> report.
//
// Design notes:
// - curl_global_init/cleanup live here (not in HttpClient) because they are not thread-safe
//   and must be called exactly once in the process lifetime.
// - robots.txt results are cached per-domain so we only fetch once per host.
// - Parallel mode uses std::async with a SEPARATE HttpClient per task because curl handles
//   are not thread-safe.
//
// References:
// - curl_global_init thread safety: https://curl.se/libcurl/c/curl_global_init.html
// - std::async for parallel execution: https://en.cppreference.com/w/cpp/thread/async

#include <algorithm>
#include <future>
#include <iostream>
#include <map>
#include <string>
#include <vector>

#include <curl/curl.h>

#include "http_bot/config_parser.hpp"
#include "http_bot/http_client.hpp"
#include "http_bot/result_formatter.hpp"
#include "http_bot/robots_parser.hpp"

namespace {

/// Extract the scheme + host from a URL (e.g., "https://example.com/path" -> "https://example.com")
std::string extract_domain(const std::string& url) {
    auto scheme_end = url.find("://");
    if (scheme_end == std::string::npos) return url;

    auto path_start = url.find('/', scheme_end + 3);
    if (path_start == std::string::npos) return url;

    return url.substr(0, path_start);
}

/// Extract the path component from a URL (e.g., "https://example.com/foo" -> "/foo")
std::string extract_path(const std::string& url) {
    auto scheme_end = url.find("://");
    if (scheme_end == std::string::npos) return "/";

    auto path_start = url.find('/', scheme_end + 3);
    if (path_start == std::string::npos) return "/";

    return url.substr(path_start);
}

/// Print usage instructions and exit.
void print_usage(const char* program_name) {
    std::cerr << "Usage: " << program_name << " <config.json> [options]\n"
              << "\nOptions:\n"
              << "  --output <path>   Save results to a JSON file\n"
              << "  --save-dir <dir>  Save fetched HTML bodies to individual files in <dir>\n"
              << "  --parallel        Fetch URLs concurrently using async tasks\n"
              << "  --verbose         Print extra diagnostic information\n"
              << "  --help            Show this help message\n";
}

}  // namespace

int main(int argc, char* argv[]) {
    // --- Initialize libcurl globally (must happen before any curl handle is created) ---
    if (curl_global_init(CURL_GLOBAL_ALL) != 0) {
        std::cerr << "Fatal: curl_global_init() failed\n";
        return 1;
    }

    // --- Parse command-line arguments ---
    if (argc < 2) {
        print_usage(argv[0]);
        curl_global_cleanup();
        return 1;
    }

    std::string config_path;
    std::string output_path;
    std::string save_dir;
    bool parallel = false;
    bool verbose = false;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            print_usage(argv[0]);
            curl_global_cleanup();
            return 0;
        } else if (arg == "--output" && i + 1 < argc) {
            output_path = argv[++i];
        } else if (arg == "--save-dir" && i + 1 < argc) {
            save_dir = argv[++i];
        } else if (arg == "--parallel") {
            parallel = true;
        } else if (arg == "--verbose") {
            verbose = true;
        } else if (config_path.empty() && arg[0] != '-') {
            config_path = arg;
        } else {
            std::cerr << "Unknown option: " << arg << "\n";
            print_usage(argv[0]);
            curl_global_cleanup();
            return 1;
        }
    }

    if (config_path.empty()) {
        std::cerr << "Error: no config file specified\n";
        print_usage(argv[0]);
        curl_global_cleanup();
        return 1;
    }

    // --- Load and validate configuration ---
    http_bot::BotConfig config;
    try {
        config = http_bot::ConfigParser::load(config_path);
    } catch (const std::exception& e) {
        std::cerr << "Config error: " << e.what() << "\n";
        curl_global_cleanup();
        return 1;
    }

    std::cout << "Bot: " << config.bot_name << "\n"
              << "URLs to fetch: " << config.requests.size() << "\n";

    // --- Set up the HTTP client ---
    http_bot::HttpClient client(config.bot_name);
    client.set_timeout(30);
    client.set_max_redirects(5);
    client.set_max_retries(3);

    // --- Fetch and cache robots.txt per domain ---
    // We only fetch robots.txt once per host even if the config lists multiple URLs on the
    // same domain. The cache maps domain -> parsed RobotsParser.
    std::map<std::string, http_bot::RobotsParser> robots_cache;

    // Also track domains where robots.txt fetch returned 5xx (we block conservatively)
    std::map<std::string, bool> robots_server_error;

    for (const auto& entry : config.requests) {
        std::string domain = extract_domain(entry.url);
        if (robots_cache.count(domain) > 0 || robots_server_error.count(domain) > 0) {
            continue;  // Already fetched for this domain
        }

        std::string robots_url = domain + "/robots.txt";
        if (verbose) {
            std::cout << "Fetching robots.txt from " << robots_url << "\n";
        }

        auto robots_response = client.get(robots_url);

        http_bot::RobotsParser parser;
        if (robots_response.success) {
            parser.parse(robots_response.body);
            robots_cache[domain] = parser;
        } else if (robots_response.status_code >= 500 && robots_response.status_code < 600) {
            // 5xx on robots.txt: be conservative, block all paths on this host
            robots_server_error[domain] = true;
            if (verbose) {
                std::cout << "  robots.txt returned " << robots_response.status_code
                          << " -- blocking all paths on " << domain << " (conservative)\n";
            }
        } else {
            // 404 or network error: treat as "no restrictions" (standard practice)
            robots_cache[domain] = parser;  // Empty parser allows everything
            if (verbose) {
                std::cout << "  robots.txt not found or unavailable -- allowing all paths\n";
            }
        }
    }

    // --- Filter out requests blocked by robots.txt ---
    std::vector<http_bot::RequestEntry> allowed_requests;
    for (const auto& entry : config.requests) {
        std::string domain = extract_domain(entry.url);
        std::string path = extract_path(entry.url);

        // If robots.txt returned 5xx, block conservatively
        if (robots_server_error.count(domain) > 0) {
            std::cout << "[blocked] " << entry.name << " (" << entry.url
                      << ") -- robots.txt server error, blocking conservatively\n";
            continue;
        }

        auto it = robots_cache.find(domain);
        if (it != robots_cache.end()) {
            if (!it->second.is_allowed(path, config.bot_name)) {
                std::cout << "[blocked] " << entry.name << " (" << entry.url
                          << ") -- disallowed by robots.txt\n";
                continue;
            }
        }

        allowed_requests.push_back(entry);
    }

    if (allowed_requests.empty()) {
        std::cout << "No requests to execute (all blocked by robots.txt)\n";
        curl_global_cleanup();
        return 0;
    }

    // --- Execute requests ---
    std::vector<std::pair<std::string, http_bot::HttpResponse>> results;
    bool any_failed = false;

    if (parallel) {
        // Parallel mode: launch each request in an async task with its OWN HttpClient
        // (curl easy handles are NOT thread-safe, so sharing is not an option)
        std::cout << "\nFetching " << allowed_requests.size() << " URLs in parallel...\n";

        struct AsyncTask {
            std::string name;
            std::future<http_bot::HttpResponse> future;
        };

        std::vector<AsyncTask> tasks;
        tasks.reserve(allowed_requests.size());

        for (const auto& entry : allowed_requests) {
            // Capture by value so each async task has its own copy
            std::string bot_name = config.bot_name;
            std::string url = entry.url;

            tasks.push_back({entry.name,
                             std::async(std::launch::async, [bot_name, url]() {
                                 // Each task creates its own HttpClient (separate curl handle)
                                 http_bot::HttpClient task_client(bot_name);
                                 task_client.set_timeout(30);
                                 task_client.set_max_redirects(5);
                                 task_client.set_max_retries(3);
                                 return task_client.get(url);
                             })});
        }

        // Collect results in submission order
        for (auto& task : tasks) {
            auto response = task.future.get();
            http_bot::ResultFormatter::print_result(task.name, response);
            if (!response.success) any_failed = true;
            results.emplace_back(task.name, std::move(response));
        }
    } else {
        // Sequential mode: reuse the single HttpClient for all requests
        std::cout << "\nFetching " << allowed_requests.size() << " URLs sequentially...\n";

        for (const auto& entry : allowed_requests) {
            auto response = client.get(entry.url);
            http_bot::ResultFormatter::print_result(entry.name, response);
            if (!response.success) any_failed = true;
            results.emplace_back(entry.name, std::move(response));
        }
    }

    // --- Summary and output ---
    http_bot::ResultFormatter::print_summary(results);

    if (!output_path.empty()) {
        try {
            http_bot::ResultFormatter::save_json(results, output_path);
        } catch (const std::exception& e) {
            std::cerr << "Error saving results: " << e.what() << "\n";
            any_failed = true;
        }
    }

    // Save fetched HTML bodies to individual files for inspection
    if (!save_dir.empty()) {
        try {
            http_bot::ResultFormatter::save_bodies(results, save_dir);
        } catch (const std::exception& e) {
            std::cerr << "Error saving bodies: " << e.what() << "\n";
            any_failed = true;
        }
    }

    // --- Cleanup ---
    curl_global_cleanup();

    return any_failed ? 1 : 0;
}
