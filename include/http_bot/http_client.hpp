// http_client.hpp
// Wraps libcurl into a safe, modern C++ interface for making HTTP GET requests.
// Handles connection reuse, retries with exponential backoff, and timing metrics.
//
// References:
// - libcurl easy interface: https://curl.se/libcurl/c/libcurl-easy.html
// - curl_easy_setopt options: https://curl.se/libcurl/c/curl_easy_setopt.html
// - curl_easy_getinfo timing: https://curl.se/libcurl/c/curl_easy_getinfo.html

#ifndef HTTP_BOT_HTTP_CLIENT_HPP
#define HTTP_BOT_HTTP_CLIENT_HPP

#include <memory>
#include <string>

// Forward-declare the curl handle type so we don't leak curl headers into consumers.
// This keeps the CURL dependency PRIVATE at the CMake level.
typedef void CURL;

namespace http_bot {

/// Holds everything we care about from an HTTP response: status, body, timing, errors.
struct HttpResponse {
    long status_code = 0;
    std::string body;
    std::string headers;
    double total_time_ms = 0.0;
    double dns_time_ms = 0.0;
    double connect_time_ms = 0.0;
    std::string effective_url;
    std::string error_message;  // empty on success
    bool success = false;
};

/// Custom deleter for CURL* so we can use unique_ptr with curl handles.
struct CurlDeleter {
    void operator()(CURL* handle) const;
};

/// RAII wrapper around a libcurl easy handle.
/// Not copyable (curl handles are per-connection state), but movable for container use.
class HttpClient {
public:
    explicit HttpClient(const std::string& user_agent);
    ~HttpClient();

    // Non-copyable: each instance owns a unique curl handle with its own connection pool
    HttpClient(const HttpClient&) = delete;
    HttpClient& operator=(const HttpClient&) = delete;

    // Movable: supports placing clients into containers or returning from functions
    HttpClient(HttpClient&& other) noexcept;
    HttpClient& operator=(HttpClient&& other) noexcept;

    /// Perform an HTTP GET request and return the full response with timing metrics.
    HttpResponse get(const std::string& url) const;

    void set_timeout(long timeout_seconds);
    void set_max_redirects(long max_redirects);
    void set_max_retries(int retries);

private:
    std::unique_ptr<CURL, CurlDeleter> handle_;
    std::string user_agent_;
    long timeout_seconds_ = 30;
    long max_redirects_ = 5;
    int max_retries_ = 3;

    /// libcurl write callback -- appends received data to a std::string.
    static size_t write_callback(void* contents, size_t size, size_t nmemb, void* userp);

    /// libcurl header callback -- captures response headers separately.
    static size_t header_callback(void* contents, size_t size, size_t nmemb, void* userp);

    /// Configure common curl options before each request.
    void setup_handle(const std::string& url, std::string* body, std::string* headers,
                      char* error_buffer) const;
};

}  // namespace http_bot

#endif  // HTTP_BOT_HTTP_CLIENT_HPP
