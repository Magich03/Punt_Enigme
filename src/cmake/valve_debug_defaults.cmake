# Injected into every CMake project via CMAKE_PROJECT_INCLUDE (see tools/generate_projects.py).
# Valve's VPC Debug configs build with _HAS_ITERATOR_DEBUGGING=0 (=> _ITERATOR_DEBUG_LEVEL 0);
# CMake-built libraries must match or MSVC refuses to link them (LNK2038).
add_compile_definitions($<$<CONFIG:Debug>:_HAS_ITERATOR_DEBUGGING=0>)
