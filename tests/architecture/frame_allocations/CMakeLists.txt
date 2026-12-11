# The allocation counter of CA-09 (specs/0000-fundacao/spec.md). It replaces the global allocation functions of
# C++ for the whole program that links it, which the cpp-rules check allows only in this folder. Only a test
# program of its own links it, never a module. It is an object library, so its replacements always reach the
# program.
#
# Before main, it also gives SDL memory functions that count (CA-04 of specs/0004-visualizador/spec.md), through
# the platform module, the only one that talks to SDL besides the renderer (INV-10).
add_library(nexum_test_allocation_counter OBJECT AllocationCounter.cpp)
target_include_directories(nexum_test_allocation_counter PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(nexum_test_allocation_counter PUBLIC Nexum::Platform)
nexum_apply_defaults(nexum_test_allocation_counter)
