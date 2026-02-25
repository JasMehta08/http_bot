# CompilerWarnings.cmake
# Provides a reusable function to apply strict compiler warnings to any target.
# Catching issues at compile time is far cheaper than debugging them at runtime.

function(set_project_warnings target_name)
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR CMAKE_CXX_COMPILER_ID STREQUAL "Clang"
       OR CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang")
        # GCC/Clang warning flags -- each flag catches a distinct class of bugs:
        #   -Wall -Wextra       : broad baseline warnings
        #   -Wpedantic          : strict ISO C++ conformance
        #   -Wshadow            : variable shadowing (common source of subtle bugs)
        #   -Wconversion        : implicit narrowing conversions
        #   -Wsign-conversion   : signed/unsigned mismatches
        #   -Wnull-dereference  : potential null pointer dereferences
        #   -Wformat=2          : printf/scanf format string issues
        target_compile_options(${target_name} PRIVATE
            -Wall -Wextra -Wpedantic
            -Wshadow
            -Wconversion -Wsign-conversion
            -Wnull-dereference
            -Wformat=2
        )
    elseif(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
        # MSVC equivalent: /W4 enables most useful warnings, /permissive- enforces
        # standards conformance (important for cross-platform code)
        target_compile_options(${target_name} PRIVATE /W4 /permissive-)
    endif()
endfunction()
