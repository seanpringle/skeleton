cmake_minimum_required(VERSION 3.25)
project(skeleton VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(FetchContent)

FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.92.7
)
FetchContent_MakeAvailable(imgui)

find_package(SDL3 REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(Catch2 REQUIRED)

# ── fontconfig (font discovery on Linux) ──
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(FONTCONFIG fontconfig)
endif()
if(NOT FONTCONFIG_FOUND)
    find_package(Fontconfig REQUIRED)
endif()

# ── md4c (Markdown parser) ──
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(MD4C md4c)
endif()
if(MD4C_FOUND)
    message(STATUS "Found md4c: ${MD4C_LIBRARIES}")
    add_library(skel_md4c INTERFACE IMPORTED)
    target_include_directories(skel_md4c INTERFACE ${MD4C_INCLUDE_DIRS})
    target_link_libraries(skel_md4c INTERFACE ${MD4C_LIBRARIES})
else()
    find_library(MD4C_LIB md4c REQUIRED)
    message(STATUS "Found md4c (find_library): ${MD4C_LIB}")
    add_library(skel_md4c INTERFACE IMPORTED)
    target_link_libraries(skel_md4c INTERFACE ${MD4C_LIB})
endif()

# ── Framework sources ──
set(SKEL_SOURCES
    src/framework.cpp
    src/gui_markdown.cpp
    src/image_cache.cpp
    src/attachment.cpp
    src/stb_impl.cpp
    src/types.cpp
    src/config.cpp
)

# ── ImGui source files ──
set(IMGUI_SOURCES
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_demo.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_sdlrenderer3.cpp
)

# ── Skeleton framework (static library) ──
add_library(skeleton STATIC
    ${SKEL_SOURCES}
    ${IMGUI_SOURCES}
)
target_include_directories(skeleton PUBLIC src vendor/stb)
target_include_directories(skeleton PUBLIC ${imgui_SOURCE_DIR})
target_include_directories(skeleton PUBLIC ${imgui_SOURCE_DIR}/backends)
target_include_directories(skeleton PUBLIC ${imgui_SOURCE_DIR}/misc/cpp)
target_compile_definitions(skeleton PUBLIC IMGUI_USE_WCHAR32=1)
if(FONTCONFIG_FOUND)
    target_compile_definitions(skeleton PRIVATE SKEL_HAVE_FONTCONFIG=1)
    target_include_directories(skeleton PRIVATE ${FONTCONFIG_INCLUDE_DIRS})
    target_link_libraries(skeleton PUBLIC SDL3::SDL3 skel_md4c OpenSSL::Crypto ${FONTCONFIG_LIBRARIES})
else()
    target_link_libraries(skeleton PUBLIC SDL3::SDL3 skel_md4c OpenSSL::Crypto Fontconfig::Fontconfig)
endif()

# ── Example app ──
add_executable(app app/main.cpp app/app.cpp)
target_link_libraries(app PRIVATE skeleton)

# ── Test targets ──
add_executable(test_markdown tests/test_markdown.cpp)
target_include_directories(test_markdown PRIVATE src vendor/stb)
target_include_directories(test_markdown PRIVATE ${imgui_SOURCE_DIR})
target_include_directories(test_markdown PRIVATE ${imgui_SOURCE_DIR}/backends)
target_include_directories(test_markdown PRIVATE ${imgui_SOURCE_DIR}/misc/cpp)
target_compile_definitions(test_markdown PRIVATE IMGUI_USE_WCHAR32=1)
target_sources(test_markdown PRIVATE src/types.cpp)
target_link_libraries(test_markdown PRIVATE SDL3::SDL3 skel_md4c Catch2::Catch2WithMain)
if(FONTCONFIG_FOUND)
    target_compile_definitions(test_markdown PRIVATE SKEL_HAVE_FONTCONFIG=1)
    target_include_directories(test_markdown PRIVATE ${FONTCONFIG_INCLUDE_DIRS})
    target_link_libraries(test_markdown PRIVATE ${FONTCONFIG_LIBRARIES})
else()
    target_link_libraries(test_markdown PRIVATE Fontconfig::Fontconfig)
endif()

include(CTest)
include(Catch)
catch_discover_tests(test_markdown)
