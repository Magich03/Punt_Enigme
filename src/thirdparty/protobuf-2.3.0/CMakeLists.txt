cmake_minimum_required(VERSION 3.24)
project(Portal2Protobuf LANGUAGES CXX)
if(NOT MSVC)
    message(FATAL_ERROR "This configuration currently validates the Windows MSVC ABI only.")
endif()
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/vsprojects/config.h" protobuf_config)
string(REPLACE "_MSC_VER < 1310 || _MSC_VER >= 1600" "_MSC_VER < 1310 || (_MSC_VER >= 1600 && _MSC_VER < 1900)" protobuf_config "${protobuf_config}")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/include/config.h" "${protobuf_config}")
add_library(libprotobuf STATIC
    src/google/protobuf/io/coded_stream.cc
    src/google/protobuf/stubs/common.cc
    src/google/protobuf/descriptor.cc
    src/google/protobuf/descriptor.pb.cc
    src/google/protobuf/descriptor_database.cc
    src/google/protobuf/dynamic_message.cc
    src/google/protobuf/extension_set.cc
    src/google/protobuf/extension_set_heavy.cc
    src/google/protobuf/generated_message_reflection.cc
    src/google/protobuf/generated_message_util.cc
    src/google/protobuf/io/gzip_stream.cc
    src/google/protobuf/stubs/hash.cc
    src/google/protobuf/compiler/importer.cc
    src/google/protobuf/message.cc
    src/google/protobuf/message_lite.cc
    src/google/protobuf/stubs/once.cc
    src/google/protobuf/compiler/parser.cc
    src/google/protobuf/io/printer.cc
    src/google/protobuf/reflection_ops.cc
    src/google/protobuf/repeated_field.cc
    src/google/protobuf/service.cc
    src/google/protobuf/stubs/structurally_valid.cc
    src/google/protobuf/stubs/strutil.cc
    src/google/protobuf/stubs/substitute.cc
    src/google/protobuf/text_format.cc
    src/google/protobuf/io/tokenizer.cc
    src/google/protobuf/unknown_field_set.cc
    src/google/protobuf/wire_format.cc
    src/google/protobuf/wire_format_lite.cc
    src/google/protobuf/io/zero_copy_stream.cc
    src/google/protobuf/io/zero_copy_stream_impl.cc
    src/google/protobuf/io/zero_copy_stream_impl_lite.cc
)
target_include_directories(libprotobuf PUBLIC src PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/include")
target_compile_definitions(libprotobuf PRIVATE _CRT_SECURE_NO_WARNINGS _SILENCE_STDEXT_HASH_DEPRECATION_WARNINGS)
set_target_properties(libprotobuf PROPERTIES MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>" PREFIX "")
target_compile_options(libprotobuf PRIVATE /MP2 /Zi)
