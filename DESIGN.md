# Design Document

## What This Project Does

A command-line HTTP request bot that reads a JSON config file containing a list of URLs, respects each site's `robots.txt` rules, fetches the allowed URLs, and reports the results with timing metrics. Built as a GSoC Phase 1 evaluation exercise for CERN/CernVM-FS.

## High-Level Workflow

```
main.cpp orchestrates the full pipeline:

  1. curl_global_init()
  2. Parse CLI args (config path, --parallel, --output, --save-dir, --verbose)
  3. ConfigParser::load(config.json)
         |
         v
     Validate JSON schema (bot_name, requests[], URL schemes)
         |
         v
  4. Create HttpClient with bot_name as User-Agent
  5. For each unique domain in the config:
         |
         +---> Fetch <domain>/robots.txt
         +---> Parse with RobotsParser
         +---> Cache result (one fetch per domain, even with multiple URLs)
         |
  6. For each request entry:
         |
         +---> Check robots.txt rules for this path
         +---> If blocked: print warning, skip
         +---> If allowed: add to execution list
         |
  7. Execute allowed requests:
         |
         +---> Sequential: single HttpClient, one request at a time
         +---> Parallel (--parallel): std::async, separate HttpClient per task
         |
  8. ResultFormatter::print_summary() to terminal
  9. ResultFormatter::save_json() if --output provided
 10. ResultFormatter::save_bodies() if --save-dir provided
         |
         +---> Create output directory
         +---> Sanitize request names into filenames (spaces/special chars -> '_')
         +---> Write each body as <Name>.html
         |
 11. curl_global_cleanup()
```

## Architecture

Four classes, each with a single responsibility:

```
  config.json
      |
      v
 ConfigParser -----> BotConfig { bot_name, vector<RequestEntry> }
                          |
                          v
                     HttpClient ----> fetches robots.txt per domain
                          |                    |
                          |                    v
                          |              RobotsParser ----> allow/block decision
                          |
                          v
                     HttpClient ----> fetches allowed URLs
                          |
                          v
                   ResultFormatter ----> terminal output + JSON export + HTML files
```

- **ConfigParser** -- Loads JSON, validates every field with index-specific error messages. Stateless (all static methods).
- **HttpClient** -- RAII wrapper around a libcurl easy handle. Owns connection state, performs GET requests with retry logic.
- **RobotsParser** -- Parses robots.txt text into rule structures, then answers "is this path allowed?" queries. Pure logic, no I/O.
- **ResultFormatter** -- Three output modes: ANSI-colored terminal table, JSON summary file, and individual HTML body files saved to disk. Stateless.

## Key Design Decisions

### Build System: find_package + FetchContent Fallback

For libcurl, we first try `find_package(CURL QUIET)` to use a system-installed version. If that fails, we pull a pinned release via `FetchContent`. This mirrors the CVMFS project's build migration strategy: prefer system packages for speed, but guarantee hermetic builds on CI or fresh machines. nlohmann-json and GoogleTest are always fetched since they're header-only / test-only and version mismatches cause subtle bugs.

### curl_global_init Lives in main(), Not in HttpClient

`curl_global_init()` and `curl_global_cleanup()` are **not thread-safe** and must be called exactly once per process. Putting them in `HttpClient` would mean either calling them per-instance (wrong) or adding a static counter with a mutex (unnecessary complexity). Keeping them in `main()` makes the lifetime explicit and obvious.

### RAII for curl Handles via unique_ptr with Custom Deleter

A raw `CURL*` from `curl_easy_init()` must be cleaned up with `curl_easy_cleanup()`. Instead of manual new/delete patterns, we use `std::unique_ptr<CURL, CurlDeleter>`. This guarantees cleanup even if an exception is thrown, and makes `HttpClient` non-copyable by default (which is correct -- curl handles carry per-connection state that shouldn't be shared).

### Retry with Exponential Backoff + Jitter

On transient failures (5xx, 429, network errors), the client retries up to `max_retries` times. The delay doubles each attempt (`100ms * 2^attempt`) with +/-10% random jitter. The backoff prevents hammering a recovering server; the jitter prevents multiple bot instances from retrying in lockstep (thundering herd). We intentionally do **not** retry 4xx client errors (e.g., 404) since those won't change on retry.

### robots.txt: Longest Match Wins

We follow the Google robots.txt specification rather than the older de-facto standard. When both an `Allow` and `Disallow` pattern match a given path, the **longest** matching pattern wins. If they're equal length, `Allow` takes precedence. This is the most widely-adopted behavior among modern crawlers.

### robots.txt Caching Per Domain

If the config lists 5 URLs on `github.com`, we fetch `github.com/robots.txt` once and cache the parsed result. This avoids redundant network requests and is polite to the server. The cache is a simple `std::map<domain, RobotsParser>`.

### robots.txt Failure Modes

- **404 or network error**: Allow all paths (standard practice -- no robots.txt means no restrictions).
- **5xx server error**: Block all paths conservatively (we can't know the rules, so we err on the side of caution).

### Parallel Mode: Separate HttpClient Per Thread

When `--parallel` is used, each `std::async` task creates its own `HttpClient` instance. This is necessary because curl easy handles are **not** thread-safe -- sharing one handle across threads causes undefined behavior. The overhead of creating extra handles is negligible compared to network latency.

### ANSI Colors Only on TTY

`ResultFormatter` checks `isatty(STDOUT_FILENO)` before emitting ANSI escape codes. This means colors appear in interactive terminal sessions but are automatically suppressed when output is piped to a file or another program (e.g., `http-bot config.json | less`).

### Forward-Declaring CURL in the Header

The `http_client.hpp` header uses `typedef void CURL` instead of `#include <curl/curl.h>`. This keeps the curl dependency **private** at the CMake level -- consumers of `http_bot_lib` never need curl headers or link flags. Only the `.cpp` file includes the real curl headers.

### PUBLIC vs PRIVATE Linking

In `src/CMakeLists.txt`, `nlohmann_json` is linked as **PUBLIC** because `config_parser.hpp` exposes `nlohmann::json` in its interface. `CURL::libcurl` is linked as **PRIVATE** because only `.cpp` files call curl functions -- the headers hide curl behind a forward declaration. This distinction ensures consumers get exactly the dependencies they need, nothing more.

### Saving HTML Bodies to Disk

The `--save-dir` flag writes each fetched response body to an individual `.html` file. This directly addresses the evaluation requirement that the bot "should at least be able to fetch the html contents of given URLs." Without this, the HTML was fetched into memory but discarded after the summary printed.

File naming sanitizes the request name: any character that isn't alphanumeric, dash, or underscore becomes `_`. So `"CVMFS Docs"` becomes `CVMFS_Docs.html`. Files are written in binary mode to preserve the exact bytes received from the server. Failed or empty responses are skipped silently (no empty files cluttering the output directory).

### Validation Error Messages Include Array Indices

When a config entry at index 2 is missing a `url` field, the error says `"Request entry at index 2 is missing the 'url' field"` -- not just `"invalid config"`. This saves debugging time, especially with larger config files.
