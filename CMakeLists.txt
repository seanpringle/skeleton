cmake_minimum_required(VERSION 3.25)
project(skeleton VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_subdirectory(src)

# ── Optional example app ──
option(SKEL_BUILD_EXAMPLES "Build examples" ON)
if(SKEL_BUILD_EXAMPLES)
    add_subdirectory(examples/demo)
endif()

# ── Optional tests ──
option(SKEL_BUILD_TESTS "Build tests" ON)
if(SKEL_BUILD_TESTS)
    enable_testing()
    find_package(Catch2 REQUIRED)
    add_subdirectory(tests)
endif()
