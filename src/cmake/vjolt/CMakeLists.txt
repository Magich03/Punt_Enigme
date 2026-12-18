cmake_minimum_required(VERSION 3.24)
project(Portal2VJolt LANGUAGES CXX)
include(../punt_platform.cmake)
get_filename_component(PORTAL2_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(PORTAL2_SRC "${PORTAL2_ROOT}")
set(VJOLT_ROOT "${PORTAL2_SRC}/thirdparty/vphysics-jolt")
foreach(library interfaces mathlib tier1 tier2 tier0 vstdlib)
    set(library_project "${PORTAL2_SRC}/${library}/${library}${PUNT_SUFFIX}.vcxproj")
    if(NOT EXISTS "${library_project}")
        message(FATAL_ERROR "Generate the main projects first: createpuntprojects.bat")
    endif()
    file(READ "${library_project}" library_project_xml)
    string(REGEX MATCH "<ProjectGuid>\\{([^}]+)\\}</ProjectGuid>" library_guid_match "${library_project_xml}")
    if(NOT library_guid_match)
        message(FATAL_ERROR "Missing project GUID: ${library_project}")
    endif()
    include_external_msproject(${library} "${library_project}" GUID "${CMAKE_MATCH_1}" PLATFORM ${PUNT_PLATFORM})
endforeach()
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(OVERRIDE_CXX_FLAGS OFF CACHE BOOL "" FORCE)
set(INTERPROCEDURAL_OPTIMIZATION OFF CACHE BOOL "" FORCE)
set(DISABLE_CUSTOM_ALLOCATOR ON CACHE BOOL "" FORCE)
set(DEBUG_RENDERER_IN_DEBUG_AND_RELEASE ON CACHE BOOL "" FORCE)
set(FLOATING_POINT_EXCEPTIONS_ENABLED OFF CACHE BOOL "" FORCE)
foreach(feature SSE4_1 SSE4_2 AVX AVX2 AVX512 LZCNT TZCNT F16C FMADD)
    set(USE_${feature} OFF CACHE BOOL "" FORCE)
endforeach()
add_subdirectory("${VJOLT_ROOT}/joltphysics/src/Build" jolt)
add_library(vphysics SHARED
    "${VJOLT_ROOT}/vphysics_jolt/cbase.cpp"
    "${VJOLT_ROOT}/vphysics_jolt/vjolt_collide.cpp"
    "${VJOLT_ROOT}/vphysics_jolt/vjolt_collide_trace.cpp"
    "${VJOLT_ROOT}/vphysics_jolt/vjolt_constraints.cpp"
    "${VJOLT_ROOT}/vphysics_jolt/vjolt_controller_fluid.cpp"
    "${VJOLT_ROOT}/vphysics_jolt/vjolt_controller_motion.cpp"
    "${VJOLT_ROOT}/vphysics_jolt/vjolt_controller_player.cpp"
    "${VJOLT_ROOT}/vphysics_jolt/vjolt_controller_vehicle.cpp"
    "${VJOLT_ROOT}/vphysics_jolt/vjolt_controller_shadow.cpp"
    "${VJOLT_ROOT}/vphysics_jolt/vjolt_debugrender.cpp"
    "${VJOLT_ROOT}/vphysics_jolt/vjolt_environment.cpp"
    "${VJOLT_ROOT}/vphysics_jolt/vjolt_friction.cpp"
    "${VJOLT_ROOT}/vphysics_jolt/vjolt_interface.cpp"
    "${VJOLT_ROOT}/vphysics_jolt/vjolt_keyvalues_schema.cpp"
    "${VJOLT_ROOT}/vphysics_jolt/vjolt_object.cpp"
    "${VJOLT_ROOT}/vphysics_jolt/vjolt_objectpairhash.cpp"
    "${VJOLT_ROOT}/vphysics_jolt/vjolt_parse.cpp"
    "${VJOLT_ROOT}/vphysics_jolt/vjolt_querymodel.cpp"
    "${VJOLT_ROOT}/vphysics_jolt/vjolt_surfaceprops.cpp"
    "${PORTAL2_SRC}/public/collisionutils.cpp"
    "${PORTAL2_SRC}/public/filesystem_helpers.cpp"
    "${PORTAL2_SRC}/public/tier0/memoverride.cpp"
)
target_compile_features(vphysics PRIVATE cxx_std_20)
target_compile_definitions(vphysics PRIVATE GAME_PORTAL2 COMPILER_MSVC ${PUNT_DEFINES} WIN32 _WINDOWS _CRT_SECURE_NO_WARNINGS _CRT_NONSTDC_NO_DEPRECATE)
target_compile_options(vphysics PRIVATE /MP2 /Zi ${PUNT_SSE} /FI"tier0/platform.h")
target_include_directories(vphysics PRIVATE "${VJOLT_ROOT}/vphysics_jolt" "${PORTAL2_SRC}/public" "${PORTAL2_SRC}/public/tier0" "${PORTAL2_SRC}/public/tier1" "${PORTAL2_SRC}/common")
target_link_libraries(vphysics PRIVATE Jolt
    "${PUNT_BUILD}/lib/$<CONFIG>/interfaces.lib"
    "${PUNT_BUILD}/lib/$<CONFIG>/mathlib.lib"
    "${PUNT_BUILD}/lib/$<CONFIG>/tier1.lib"
    "${PUNT_BUILD}/lib/$<CONFIG>/tier2.lib"
    "${PUNT_BUILD}/bin/$<CONFIG>/tier0.lib"
    "${PUNT_BUILD}/bin/$<CONFIG>/vstdlib.lib"
    winmm)
target_link_options(vphysics PRIVATE /DEBUG ${PUNT_SAFESEH})
add_dependencies(vphysics interfaces mathlib tier1 tier2 tier0 vstdlib)

set_target_properties(vphysics PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${PUNT_BUILD}/bin/$<CONFIG>"
    ARCHIVE_OUTPUT_DIRECTORY "${PUNT_BUILD}/bin/$<CONFIG>"
    PDB_OUTPUT_DIRECTORY "${PUNT_BUILD}/bin/$<CONFIG>")
# Visual Studio post-build "Publishing to gamein" (same as the VPC projects; see tools/publish.py).
if(PORTAL2_PUBLISH_PYTHON)
    add_custom_command(TARGET vphysics POST_BUILD
        COMMAND "${PORTAL2_PUBLISH_PYTHON}" "${PUNT_TOOLS}/publish.py" "$<TARGET_FILE:vphysics>" "${PUNT_GAME_BIN}"
        COMMENT "Publishing vphysics.dll to game/bin"
        VERBATIM)
endif()
