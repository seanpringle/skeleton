# ── External dependencies (all work inside add_subdirectory) ──
include(FetchContent)

FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.92.7
)
FetchContent_MakeAvailable(imgui)

find_package(SDL3 REQUIRED)
find_package(OpenSSL REQUIRED)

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

add_definitions(-DIMGUI_DEFINE_MATH_OPERATORS)

# ── Sources ──
set(SKEL_SOURCES
    framework.cpp
    markdown.cpp
    image_cache.cpp
    helpers.cpp
    stb_impl.cpp
    config.cpp
)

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

# ── Library target ──
add_library(skeleton STATIC ${SKEL_SOURCES} ${IMGUI_SOURCES})
target_include_directories(skeleton PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}          # for "framework.h", "markdown.h", etc.
    ${CMAKE_CURRENT_SOURCE_DIR}/../vendor/stb
)
target_include_directories(skeleton PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
    ${imgui_SOURCE_DIR}/misc/cpp
)
target_compile_definitions(skeleton PUBLIC IMGUI_USE_WCHAR32=1)
if(FONTCONFIG_FOUND)
    target_compile_definitions(skeleton PRIVATE SKEL_HAVE_FONTCONFIG=1)
    target_include_directories(skeleton PRIVATE ${FONTCONFIG_INCLUDE_DIRS})
    target_link_libraries(skeleton PUBLIC SDL3::SDL3 skel_md4c OpenSSL::Crypto ${FONTCONFIG_LIBRARIES})
else()
    target_link_libraries(skeleton PUBLIC SDL3::SDL3 skel_md4c OpenSSL::Crypto Fontconfig::Fontconfig)
endif()
