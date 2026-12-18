# vphysics_box3d.dll: Source VPhysics (VPhysics031 / VPhysicsCollision007 / VPhysicsSurfaceProps001)
# on Box3D. Code: VPhysics-Box3D (https://github.com/Asphaltian/VPhysics-Box3D, MIT) in
# src/thirdparty/vphysics-box3d, ported from Source SDK 2013 to the Portal 2 interfaces and
# built against this tree's tier0/tier1. Box3D: src/thirdparty/box3d (commit 042be58 + Win32 patches).
# The default physics module (launcher.dll); -vjolt loads vphysics.dll (VPhysics-Jolt) instead.
cmake_minimum_required(VERSION 3.24)
project(Portal2VBox3D LANGUAGES C CXX)
include(../punt_platform.cmake)
get_filename_component(PORTAL2_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(PORTAL2_SRC "${PORTAL2_ROOT}")
set(BOX3D_ROOT "${PORTAL2_SRC}/thirdparty/box3d")
set(VBOX3D_ROOT "${PORTAL2_SRC}/thirdparty/vphysics-box3d")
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

# --- Box3D (C17). Win32 patches: src/ctz.h popcount, src/platform.h 64-bit atomic add.
file(GLOB BOX3D_SOURCES CONFIGURE_DEPENDS "${BOX3D_ROOT}/src/*.c")
add_library(box3d STATIC ${BOX3D_SOURCES})
set_target_properties(box3d PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED ON)
target_include_directories(box3d PUBLIC "${BOX3D_ROOT}/include" PRIVATE "${BOX3D_ROOT}/src")
target_compile_options(box3d PRIVATE /MP /W3 /Zi /fp:precise)
target_compile_definitions(box3d PRIVATE $<$<NOT:$<CONFIG:Debug>>:NDEBUG>)
# Width-8 solver; Box3D picks it at runtime only when the CPU has AVX2.
set_source_files_properties("${BOX3D_ROOT}/src/wide8.c" PROPERTIES COMPILE_OPTIONS "/arch:AVX2")

# --- qhull (convex hulls for the IVP compact surface builder)
set(QHULL_DIR "${VBOX3D_ROOT}/external/qhull")
add_library(qhull STATIC
    ${QHULL_DIR}/geom.c ${QHULL_DIR}/geom2.c ${QHULL_DIR}/global.c ${QHULL_DIR}/io.c
    ${QHULL_DIR}/mem.c ${QHULL_DIR}/merge.c ${QHULL_DIR}/poly.c ${QHULL_DIR}/poly2.c
    ${QHULL_DIR}/qhull.c ${QHULL_DIR}/qset.c ${QHULL_DIR}/stat.c ${QHULL_DIR}/user.c
    "${VBOX3D_ROOT}/src/compact_builder/qhull_sort.cpp"
    "${VBOX3D_ROOT}/src/compact_builder/qhull_build.c")
target_include_directories(qhull SYSTEM PUBLIC "${QHULL_DIR}")
target_compile_definitions(qhull PUBLIC qh_NOtrace PRIVATE _CRT_SECURE_NO_WARNINGS)
target_compile_options(qhull PRIVATE /W0 /fp:precise "/FI${VBOX3D_ROOT}/src/compact_builder/qhull_sort.h")

# --- vphysics_box3d.dll
file(GLOB VBOX3D_SOURCES CONFIGURE_DEPENDS
    "${VBOX3D_ROOT}/src/vphysics/*.cpp"
    "${VBOX3D_ROOT}/src/compact_builder/*.cpp")
list(FILTER VBOX3D_SOURCES EXCLUDE REGEX "qhull_sort\\.cpp$")
add_library(vphysics_box3d SHARED
    ${VBOX3D_SOURCES}
    "${PORTAL2_SRC}/public/tier0/memoverride.cpp")
set_source_files_properties("${PORTAL2_SRC}/public/tier0/memoverride.cpp" PROPERTIES COMPILE_OPTIONS "/W0")
target_compile_features(vphysics_box3d PRIVATE cxx_std_20)
target_compile_definitions(vphysics_box3d PRIVATE
    GAME_PORTAL2 VPHYSICS_PORTAL2 DLLNAME=vphysics_box3d
    COMPILER_MSVC ${PUNT_DEFINES} WIN32 _WIN32 _WINDOWS _USRDLL _DLL_EXT=.dll
    _CRT_SECURE_NO_WARNINGS _CRT_SECURE_NO_DEPRECATE _CRT_NONSTDC_NO_DEPRECATE
    $<$<NOT:$<CONFIG:Debug>>:NDEBUG>)
set_source_files_properties("${VBOX3D_ROOT}/src/vphysics/physics.cpp" PROPERTIES COMPILE_DEFINITIONS
    "VPHYSICS_VERSION=\"portal2-1459086\";VPHYSICS_BOX3D_VERSION=\"042be58\";VPHYSICS_PLATFORM=\"windows-${PUNT_PLATFORM}-punt\"")
target_compile_options(vphysics_box3d PRIVATE "/FI${VBOX3D_ROOT}/src/portal2_compat.h" /MP /Zi /W3 /utf-8 /fp:precise /Zc:__cplusplus /Zc:threadSafeInit- /Zc:inline /GF /Gw)
target_include_directories(vphysics_box3d PRIVATE
    "${VBOX3D_ROOT}/src" "${VBOX3D_ROOT}/src/vphysics" "${VBOX3D_ROOT}/src/compact_builder")
target_include_directories(vphysics_box3d SYSTEM PRIVATE
    "${PORTAL2_SRC}/public" "${PORTAL2_SRC}/public/tier0" "${PORTAL2_SRC}/public/tier1" "${PORTAL2_SRC}/common")
target_link_libraries(vphysics_box3d PRIVATE box3d qhull
    "${PUNT_BUILD}/lib/$<CONFIG>/interfaces.lib"
    "${PUNT_BUILD}/lib/$<CONFIG>/mathlib.lib"
    "${PUNT_BUILD}/lib/$<CONFIG>/tier1.lib"
    "${PUNT_BUILD}/lib/$<CONFIG>/tier2.lib"
    "${PUNT_BUILD}/bin/$<CONFIG>/tier0.lib"
    "${PUNT_BUILD}/bin/$<CONFIG>/vstdlib.lib"
    winmm)
target_link_options(vphysics_box3d PRIVATE /DEBUG ${PUNT_SAFESEH})
add_dependencies(vphysics_box3d interfaces mathlib tier1 tier2 tier0 vstdlib)
set_target_properties(vphysics_box3d PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${PUNT_BUILD}/bin/$<CONFIG>"
    ARCHIVE_OUTPUT_DIRECTORY "${PUNT_BUILD}/bin/$<CONFIG>"
    PDB_OUTPUT_DIRECTORY "${PUNT_BUILD}/bin/$<CONFIG>")
# Visual Studio post-build "Publishing to game\bin" (same as the VPC projects; see tools/publish.py).
if(PORTAL2_PUBLISH_PYTHON)
    add_custom_command(TARGET vphysics_box3d POST_BUILD
        COMMAND "${PORTAL2_PUBLISH_PYTHON}" "${PUNT_TOOLS}/publish.py" "$<TARGET_FILE:vphysics_box3d>" "${PUNT_GAME_BIN}"
        COMMENT "Publishing vphysics_box3d.dll to game/bin"
        VERBATIM)
endif()
