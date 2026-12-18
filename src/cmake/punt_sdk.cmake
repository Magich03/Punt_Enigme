set(PUNT_SDK "${PUNT_SRC}/utils/punt")
foreach(tool vpk bspzip hammer_run_map_launcher)
    if(tool STREQUAL "hammer_run_map_launcher")
        add_executable(${tool} "${PUNT_SDK}/run_map.cpp")
        target_link_libraries(${tool} PRIVATE shell32)
    else()
        add_executable(${tool} "${PUNT_SDK}/archive.cpp")
        target_link_libraries(${tool} PRIVATE zlib)
        if(tool STREQUAL "bspzip")
            target_compile_definitions(${tool} PRIVATE PUNT_BSPZIP)
        endif()
    endif()
    target_compile_features(${tool} PRIVATE cxx_std_17)
    target_compile_definitions(${tool} PRIVATE NOMINMAX _CRT_SECURE_NO_WARNINGS)
    set_target_properties(${tool} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${PUNT_BUILD}/bin/$<CONFIG>"
        PDB_OUTPUT_DIRECTORY "${PUNT_BUILD}/bin/$<CONFIG>")
    if(PORTAL2_PUBLISH_PYTHON)
        add_custom_command(TARGET ${tool} POST_BUILD
            COMMAND "${PORTAL2_PUBLISH_PYTHON}" "${PUNT_TOOLS}/publish.py" "$<TARGET_FILE:${tool}>" "${PUNT_GAME_BIN}"
            VERBATIM)
    endif()
endforeach()
