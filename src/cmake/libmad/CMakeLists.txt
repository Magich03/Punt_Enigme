cmake_minimum_required(VERSION 3.24)
project(Portal2MAD LANGUAGES C CXX)
include(../punt_platform.cmake)
get_filename_component(PORTAL2_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(MAD_SOURCE "${PORTAL2_ROOT}/thirdparty/libmad")
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
add_library(libmad STATIC
    "${MAD_SOURCE}/bit.c" "${MAD_SOURCE}/decoder.c" "${MAD_SOURCE}/fixed.c"
    "${MAD_SOURCE}/frame.c" "${MAD_SOURCE}/huffman.c" "${MAD_SOURCE}/layer12.c"
    "${MAD_SOURCE}/layer3.c" "${MAD_SOURCE}/stream.c" "${MAD_SOURCE}/synth.c"
    "${MAD_SOURCE}/timer.c" "${MAD_SOURCE}/version.c")
target_include_directories(libmad PRIVATE "${MAD_SOURCE}/msvc++")
target_compile_definitions(libmad PRIVATE ${PUNT_MAD} HAVE_CONFIG_H ASO_ZEROCHECK _CRT_SECURE_NO_WARNINGS)
target_compile_options(libmad PRIVATE /fp:precise)
set_target_properties(libmad PROPERTIES
    ARCHIVE_OUTPUT_DIRECTORY "${PUNT_BUILD}/lib/$<CONFIG>")

add_library(vaudio_mad SHARED "${PUNT_SRC}/engine/voice_codecs/mad/vaudio_mad.cpp")
target_compile_features(vaudio_mad PRIVATE cxx_std_17)
target_include_directories(vaudio_mad PRIVATE "${MAD_SOURCE}/msvc++" "${PUNT_SRC}/public")
target_link_libraries(vaudio_mad PRIVATE libmad)
set_target_properties(vaudio_mad PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${PUNT_BUILD}/bin/$<CONFIG>"
    ARCHIVE_OUTPUT_DIRECTORY "${PUNT_BUILD}/lib/$<CONFIG>"
    PDB_OUTPUT_DIRECTORY "${PUNT_BUILD}/bin/$<CONFIG>")
if(PORTAL2_PUBLISH_PYTHON)
    add_custom_command(TARGET vaudio_mad POST_BUILD
        COMMAND "${PORTAL2_PUBLISH_PYTHON}" "${PUNT_TOOLS}/publish.py" "$<TARGET_FILE:vaudio_mad>" "${PUNT_GAME_BIN}"
        VERBATIM)
endif()
