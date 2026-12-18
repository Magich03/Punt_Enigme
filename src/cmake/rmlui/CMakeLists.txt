cmake_minimum_required(VERSION 3.24)
project(Portal2RmlUi LANGUAGES C CXX)
include(../punt_platform.cmake)
get_filename_component(PORTAL2_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(THIRDPARTY "${PORTAL2_ROOT}/thirdparty")

set(CMAKE_POLICY_DEFAULT_CMP0091 NEW)
set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(RMLUI_LIB_DIR "${PUNT_BUILD}/rmlui/lib")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${RMLUI_LIB_DIR}")
set(CMAKE_DISABLE_FIND_PACKAGE_Freetype ON)
set(CMAKE_DISABLE_FIND_PACKAGE_lunasvg ON)

set(FT_DISABLE_ZLIB ON CACHE BOOL "" FORCE)
set(FT_DISABLE_BZIP2 ON CACHE BOOL "" FORCE)
set(FT_DISABLE_PNG ON CACHE BOOL "" FORCE)
set(FT_DISABLE_HARFBUZZ ON CACHE BOOL "" FORCE)
set(FT_DISABLE_BROTLI ON CACHE BOOL "" FORCE)
set(SKIP_INSTALL_ALL ON CACHE BOOL "" FORCE)
add_subdirectory("${THIRDPARTY}/freetype" freetype EXCLUDE_FROM_ALL)
add_library(Freetype::Freetype ALIAS freetype)

set(LUNASVG_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(PLUTOVG_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
add_subdirectory("${THIRDPARTY}/lunasvg" lunasvg EXCLUDE_FROM_ALL)

set(RMLUI_SAMPLES OFF CACHE BOOL "" FORCE)
set(RMLUI_SVG_PLUGIN ON CACHE BOOL "" FORCE)
set(RMLUI_LOTTIE_PLUGIN OFF CACHE BOOL "" FORCE)
set(RMLUI_LUA_BINDINGS OFF CACHE BOOL "" FORCE)
set(RMLUI_FONT_ENGINE "freetype" CACHE STRING "" FORCE)
set(RMLUI_INSTALL_TARGETS OFF CACHE BOOL "" FORCE)
set(RMLUI_PRECOMPILED_HEADERS OFF CACHE BOOL "" FORCE)
set(RMLUI_THIRDPARTY_CONTAINERS ON CACHE BOOL "" FORCE)
add_subdirectory("${THIRDPARTY}/RmlUi" RmlUi)

foreach(target freetype plutovg lunasvg rmlui_core rmlui_debugger)
    if(TARGET ${target})
        set_target_properties(${target} PROPERTIES
            ARCHIVE_OUTPUT_DIRECTORY "${RMLUI_LIB_DIR}"
            COMPILE_PDB_NAME "${target}"
            COMPILE_PDB_OUTPUT_DIRECTORY "${RMLUI_LIB_DIR}")
        target_compile_options(${target} PRIVATE /MP /Zi)
    endif()
endforeach()

add_custom_target(rmlui_libs ALL DEPENDS freetype plutovg lunasvg rmlui_core rmlui_debugger)
