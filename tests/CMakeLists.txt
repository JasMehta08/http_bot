# tests/CMakeLists.txt
# Builds and registers all unit and integration tests.
# GoogleTest's gtest_discover_tests automatically registers each TEST() as a CTest case.

include(GoogleTest)

add_executable(http_bot_tests
    test_robots_parser.cpp
    test_config_parser.cpp
    test_http_client.cpp
)

target_link_libraries(http_bot_tests
    PRIVATE http_bot_lib GTest::gtest_main
)

set_project_warnings(http_bot_tests)

gtest_discover_tests(http_bot_tests)
