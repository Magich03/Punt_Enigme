cmake_minimum_required(VERSION 3.24)
project(Portal2Localize LANGUAGES CXX)
include(../punt_platform.cmake)
get_filename_component(PORTAL2_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(PORTAL2_SRC "${PORTAL2_ROOT}")
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
foreach(library interfaces tier1 tier2 tier0 vstdlib)
    set(library_project "${PORTAL2_SRC}/${library}/${library}${PUNT_SUFFIX}.vcxproj")
    file(READ "${library_project}" project_xml)
    string(REGEX MATCH "<ProjectGuid>\\{([^}]+)\\}</ProjectGuid>" guid_match "${project_xml}")
    include_external_msproject(${library} "${library_project}" GUID "${CMAKE_MATCH_1}" PLATFORM ${PUNT_PLATFORM})
endforeach()
add_library(localize SHARED
    "${PORTAL2_SRC}/localize/localize.cpp"
    "${PORTAL2_SRC}/public/registry.cpp"
    "${PORTAL2_SRC}/public/UnicodeFileHelpers.cpp"
    "${PORTAL2_SRC}/public/tier0/memoverride.cpp")
target_compile_definitions(localize PRIVATE WIN32 COMPILER_MSVC ${PUNT_DEFINES}
    MEMOVERRIDE_MODULE=localize _CRT_SECURE_NO_WARNINGS _CRT_NONSTDC_NO_DEPRECATE)
target_include_directories(localize PRIVATE "${PORTAL2_SRC}/public"
    "${PORTAL2_SRC}/public/tier0" "${PORTAL2_SRC}/public/tier1" "${PORTAL2_SRC}/common")
target_compile_options(localize PRIVATE /Zi /MP2)
target_link_options(localize PRIVATE /DEBUG)
target_link_libraries(localize PRIVATE
    "${PUNT_BUILD}/lib/$<CONFIG>/interfaces.lib"
    "${PUNT_BUILD}/lib/$<CONFIG>/tier1.lib"
    "${PUNT_BUILD}/lib/$<CONFIG>/tier2.lib"
    "${PUNT_BUILD}/bin/$<CONFIG>/tier0.lib"
    "${PUNT_BUILD}/bin/$<CONFIG>/vstdlib.lib"
    advapi32 user32)
add_dependencies(localize interfaces tier1 tier2 tier0 vstdlib)
set_target_properties(localize PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${PUNT_BUILD}/bin/$<CONFIG>"
    ARCHIVE_OUTPUT_DIRECTORY "${PUNT_BUILD}/bin/$<CONFIG>"
    PDB_OUTPUT_DIRECTORY "${PUNT_BUILD}/bin/$<CONFIG>")
# Visual Studio post-build "Publishing to game\bin" (same as the VPC projects; see tools/publish.py).
if(PORTAL2_PUBLISH_PYTHON)
    add_custom_command(TARGET localize POST_BUILD
        COMMAND "${PORTAL2_PUBLISH_PYTHON}" "${PUNT_TOOLS}/publish.py" "$<TARGET_FILE:localize>" "${PUNT_GAME_BIN}"
        COMMENT "Publishing localize.dll to game/bin"
        VERBATIM)
endif()
