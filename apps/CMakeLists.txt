# apps/CMakeLists.txt
# Builds the main http-bot executable.
# Linking is PRIVATE because main.cpp is a leaf node -- nothing else depends on it.

add_executable(http-bot main.cpp)
target_link_libraries(http-bot PRIVATE http_bot_lib)
set_project_warnings(http-bot)
