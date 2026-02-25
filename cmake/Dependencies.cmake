# Dependencies.cmake
# Manages all third-party dependencies for the project.
#
# Strategy: try system-installed packages first via find_package, falling back to
# FetchContent for hermetic builds. This layered approach mirrors the CVMFS GSoC
# project's migration strategy -- use what's available, but guarantee builds work
# everywhere by fetching dependencies when needed.
#
# References:
# - CMake FetchContent module: https://cmake.org/cmake/help/latest/module/FetchContent.html
# - CMake find_package: https://cmake.org/cmake/help/latest/command/find_package.html
# - libcurl CMake integration: https://curl.se/docs/install.html
# - nlohmann/json CMake usage: https://github.com/nlohmann/json#cmake
# - GoogleTest Quickstart (CMake): https://google.github.io/googletest/quickstart-cmake.html

include(FetchContent)

# --- libcurl ---
# Prefer a system-installed curl via find_package (faster builds, avoids recompilation).
# If not found, pull a known-good release via FetchContent and build it statically.
# This find_package-then-FetchContent pattern mirrors the CVMFS build migration strategy:
# leverage existing system packages where available, but guarantee hermetic builds on CI
# and fresh developer machines without requiring manual dependency installation.
find_package(CURL QUIET)
if(NOT CURL_FOUND)
    message(STATUS "System curl not found -- fetching curl 8.7.1 via FetchContent")
    FetchContent_Declare(
        curl
        URL https://github.com/curl/curl/releases/download/curl-8_7_1/curl-8.7.1.tar.xz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    # Build curl as a static library only; we don't need the curl CLI executable
    set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
    set(BUILD_CURL_EXE OFF CACHE BOOL "" FORCE)
    set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
    set(CURL_DISABLE_INSTALL ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(curl)

    # After FetchContent, the target is 'libcurl_static'. Create an alias
    # matching the find_package target name so the rest of CMake can use CURL::libcurl uniformly.
    if(NOT TARGET CURL::libcurl)
        add_library(CURL::libcurl ALIAS libcurl_static)
    endif()
endif()

# --- nlohmann/json ---
# Header-only library, always fetched to avoid version mismatches.
# The tar.xz release includes only what we need (no tests, benchmarks, etc.).
FetchContent_Declare(
    nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(nlohmann_json)

# --- Google Test ---
# Only needed when building tests; guard with BUILD_TESTS to avoid pulling it in release builds.
if(BUILD_TESTS)
    FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    # Prevent gtest from overriding the parent project's compiler/linker settings on Windows
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)
endif()
