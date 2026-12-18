cmake_minimum_required(VERSION 3.24)
project(PuntCinema LANGUAGES C CXX)
include(../punt_platform.cmake)
set(CMAKE_CXX_STANDARD 20)
include("${PUNT_SRC}/thirdparty/binkdec/binkdec.cmake")
target_compile_definitions(binkdec PRIVATE _CRT_SECURE_NO_WARNINGS)
add_library(cinema SHARED "${PUNT_SRC}/cinema/cinema.cpp" "${PUNT_SRC}/public/icinema.h")
target_include_directories(cinema PRIVATE "${PUNT_SRC}/thirdparty/pl_mpeg" "${PUNT_SRC}/public")
target_compile_definitions(cinema PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX)
target_link_libraries(cinema PRIVATE binkdec winmm mfplay mfplat mfuuid ole32 user32)
foreach(module binkdec cinema)
    set_target_properties(${module} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${PUNT_BUILD}/bin/$<CONFIG>"
        ARCHIVE_OUTPUT_DIRECTORY "${PUNT_BUILD}/lib/$<CONFIG>"
        PDB_OUTPUT_DIRECTORY "${PUNT_BUILD}/bin/$<CONFIG>")
    if(PORTAL2_PUBLISH_PYTHON)
        add_custom_command(TARGET ${module} POST_BUILD
            COMMAND "${PORTAL2_PUBLISH_PYTHON}" "${PUNT_TOOLS}/publish.py" "$<TARGET_FILE:${module}>" "${PUNT_GAME_BIN}"
            VERBATIM)
    endif()
endforeach()
