# http-bot

A C++ HTTP request bot that fetches HTML content from URLs defined in a JSON configuration file, respecting robots.txt rules, and saves the fetched pages to disk. Built as a GSoC evaluation exercise for CERN/CernVM-FS.

## Quick Start

```bash
# Build
cmake --preset debug
cmake --build build/debug

# Run -- fetch URLs and save the HTML content
./build/debug/apps/http-bot data/sample_requests.json --save-dir output/

# Run tests
cd build/debug && ctest --output-on-failure
```

This will fetch all URLs from `data/sample_requests.json`, respect each site's `robots.txt`, print a summary table with status codes and timing, and save the fetched HTML to `output/Google.html`, `output/GitHub.html`, etc.

## Build

```bash
cmake --preset debug
cmake --build build/debug
```

For an optimized release build (without tests):

```bash
cmake --preset release
cmake --build build/release
```

## Run

### Basic usage -- fetch and display results

```bash
./build/debug/apps/http-bot data/sample_requests.json
```

This fetches all URLs and prints a summary table (status codes, body sizes, timing), but does not save the HTML content anywhere.

### Save fetched HTML to disk

```bash
./build/debug/apps/http-bot data/sample_requests.json --save-dir output/
```

Each response body is saved as a separate file named after the request (e.g., `output/Google.html`, `output/CVMFS_Docs.html`). The directory is created automatically. Filenames are sanitized -- spaces and special characters become underscores.

### Save results summary as JSON

```bash
./build/debug/apps/http-bot data/sample_requests.json --output results.json
```

Writes a JSON array with status codes, body sizes, timing, and success/failure for each request.

### Fetch in parallel

```bash
./build/debug/apps/http-bot data/sample_requests.json --parallel --save-dir output/
```

Launches all requests concurrently using `std::async`. Each async task gets its own `HttpClient` (curl handles are not thread-safe).

### All options together

```bash
./build/debug/apps/http-bot data/sample_requests.json \
    --parallel \
    --verbose \
    --output results.json \
    --save-dir output/
```

### CLI Flags

| Flag | Description |
|---|---|
| `--save-dir <dir>` | Save fetched HTML response bodies to individual files in `<dir>` |
| `--output <path>` | Save results summary (status, timing, sizes) to a JSON file |
| `--parallel` | Fetch URLs concurrently using async tasks |
| `--verbose` | Print extra diagnostic information (e.g., robots.txt fetches) |
| `--help` | Show usage information |

## Config File Format

```json
{
  "bot_name": "CERNBot/1.0",
  "requests": [
    { "name": "Google", "url": "https://www.google.com" },
    { "name": "GitHub", "url": "https://www.github.com" }
  ]
}
```

- `bot_name` -- Used as the HTTP `User-Agent` header (required by the evaluators)
- `requests` -- Array of `{ name, url }` entries. Each URL must start with `http://` or `https://`

## Tests

```bash
cd build/debug && ctest --output-on-failure
```

18 tests in total:
- **8 RobotsParser tests** -- pure unit tests (no network), covering disallow, allow override, wildcards, anchors, bot-specific rules, edge cases
- **6 ConfigParser tests** -- pure unit tests (no network), covering valid parsing, missing fields, bad schemes, malformed JSON
- **4 HttpClient integration tests** -- require network access to httpbin.org, covering GET 200, 404, redirects, and User-Agent verification

## Architecture

The project is organized into four core classes:

- **HttpClient** -- RAII wrapper around libcurl with retry logic, exponential backoff, and timing metrics
- **RobotsParser** -- Parses robots.txt and checks path access using the Google specification (longest match wins)
- **ConfigParser** -- Loads and validates the JSON configuration with specific error messages
- **ResultFormatter** -- Displays color-coded results in the terminal, exports to JSON, and saves HTML bodies to disk

See [DESIGN.md](DESIGN.md) for detailed design decisions and rationale.

## Dependencies

All dependencies are managed automatically by CMake via FetchContent:

- **libcurl** -- HTTP requests (prefers system-installed, falls back to FetchContent)
- **nlohmann/json** -- JSON parsing
- **Google Test** -- Unit testing (only when BUILD_TESTS=ON)

No manual dependency installation is required.
