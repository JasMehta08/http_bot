# src/CMakeLists.txt
# Builds the core library that all other targets (main executable, tests) link against.
# This keeps the executable thin and makes the full API available for testing.

add_library(http_bot_lib STATIC
    http_client.cpp
    robots_parser.cpp
    config_parser.cpp
    result_formatter.cpp
)

# PUBLIC include directory so consumers (apps, tests) get our headers automatically.
# BUILD_INTERFACE generator expression ensures the path is only used during the build,
# not after install (if we ever add install rules).
target_include_directories(http_bot_lib
    PUBLIC $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
)

# nlohmann_json is PUBLIC because our headers expose json types (config_parser.hpp).
# CURL is PRIVATE because only our .cpp files call curl functions directly --
# consumers don't need curl headers or link flags.
target_link_libraries(http_bot_lib
    PUBLIC nlohmann_json::nlohmann_json
    PRIVATE CURL::libcurl
)

set_project_warnings(http_bot_lib)
