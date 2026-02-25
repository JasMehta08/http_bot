# Root CMakeLists.txt
# Top-level build configuration for the HTTP request bot.
# This project demonstrates modern CMake practices: targets-based dependency management,
# FetchContent for reproducible builds, and strict compiler warnings to catch issues early.

cmake_minimum_required(VERSION 3.20)
project(http-bot VERSION 1.0.0 LANGUAGES CXX)

# Require C++17 for structured bindings, std::optional, std::filesystem, etc.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)  # Use -std=c++17, not -std=gnu++17

# Export compile commands for IDE integration (clangd, VS Code, etc.)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Build configuration modules
include(cmake/CompilerWarnings.cmake)
include(cmake/Dependencies.cmake)

# Core library and main executable
add_subdirectory(src)
add_subdirectory(apps)

# Tests are optional -- disable with -DBUILD_TESTS=OFF for release/CI builds
option(BUILD_TESTS "Build unit tests" ON)
if(BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
