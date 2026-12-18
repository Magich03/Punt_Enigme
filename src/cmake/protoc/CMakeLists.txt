cmake_minimum_required(VERSION 3.24)
project(PuntProtoc LANGUAGES CXX)

set(BUILD_TESTING OFF)
get_filename_component(PROTO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../thirdparty/protobuf-2.3.0" ABSOLUTE)
add_subdirectory("${PROTO_ROOT}" protobuf EXCLUDE_FROM_ALL)
set(COMPILER "${PROTO_ROOT}/src/google/protobuf/compiler")

# Build the host tool with the same wire format and compiler version as the engine.
file(GLOB generators "${COMPILER}/cpp/*.cc" "${COMPILER}/java/*.cc" "${COMPILER}/python/*.cc")
list(FILTER generators EXCLUDE REGEX "test.*[.]cc$")
add_executable(protoc
    "${COMPILER}/main.cc"
    "${COMPILER}/command_line_interface.cc"
    "${COMPILER}/code_generator.cc"
    "${COMPILER}/plugin.cc"
    "${COMPILER}/plugin.pb.cc"
    "${COMPILER}/subprocess.cc"
    "${COMPILER}/zip_writer.cc"
    ${generators})
target_include_directories(protoc PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/protobuf/include")
target_compile_definitions(protoc PRIVATE _CRT_SECURE_NO_WARNINGS _SILENCE_STDEXT_HASH_DEPRECATION_WARNINGS)
target_link_libraries(protoc PRIVATE libprotobuf)
target_compile_options(protoc PRIVATE /MP2)
set_target_properties(protoc PROPERTIES MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
