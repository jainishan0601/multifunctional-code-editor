cmake_minimum_required(VERSION 3.14)

project(medit
    VERSION 1.0.0
    DESCRIPTION "Multifunctional code editor built on classic data structures"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(MEDIT_BUILD_TESTS      "Build the unit tests"                 ON)
option(MEDIT_BUILD_BENCHMARKS "Build the benchmark executable"       ON)
option(MEDIT_SANITIZE         "Build with AddressSanitizer + UBSan"  OFF)

function(medit_set_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wshadow)
    endif()
endfunction()

if(MEDIT_SANITIZE AND NOT MSVC)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
    add_link_options(-fsanitize=address,undefined)
endif()

# ---- core library -----------------------------------------------------------
add_library(medit_core
    src/Editor.cpp
    src/History.cpp
    src/Kmp.cpp
    src/LineList.cpp
    src/SyntaxHighlighter.cpp
    src/Trie.cpp)
target_include_directories(medit_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
medit_set_warnings(medit_core)

# ---- command-line editor ----------------------------------------------------
add_executable(medit src/main.cpp)
target_link_libraries(medit PRIVATE medit_core)
medit_set_warnings(medit)

# ---- tests ------------------------------------------------------------------
if(MEDIT_BUILD_TESTS)
    enable_testing()
    add_executable(medit_tests
        tests/test_main.cpp
        tests/test_editor.cpp
        tests/test_highlighter.cpp
        tests/test_history.cpp
        tests/test_kmp.cpp
        tests/test_linelist.cpp
        tests/test_trie.cpp)
    target_link_libraries(medit_tests PRIVATE medit_core)
    medit_set_warnings(medit_tests)
    add_test(NAME medit_tests COMMAND medit_tests WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
endif()

# ---- benchmarks -------------------------------------------------------------
if(MEDIT_BUILD_BENCHMARKS)
    add_executable(medit_bench bench/benchmark.cpp)
    target_link_libraries(medit_bench PRIVATE medit_core)
    medit_set_warnings(medit_bench)
endif()
