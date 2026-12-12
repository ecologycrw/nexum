# The tests use ImGui only through the single header Nexum/Authoring/Gui.hpp of the module, never by including or
# linking the library themselves (ADR 0049, item 3).

# CA-03, CA-08 and CA-10 of slice 5: the shell of the authoring tools, its context of ImGui with the files of ImGui
# turned off, its mark in the log, whose text the top-level CMakeLists.txt sets, and the input bridge.
nexum_add_tests(nexum_authoring_tests
    SOURCES InputBridgeTest.cpp ToolShellTest.cpp
    DEPS Nexum::Authoring nexum_test_log)
target_compile_definitions(nexum_authoring_tests PRIVATE NEXUM_AUTHORING_SHELL_MARK="${nexum_authoring_shell_mark}")

# CA-14 of slice 5: the memory of ImGui is asked through the global new of C++, so the allocation counter sees it,
# and the input bridge asks for none after the first frames. It is a test program of its own, because the allocation
# counter replaces the global allocation functions of C++ for the whole program that links it
# (tests/architecture/frame_allocations).
nexum_add_tests(nexum_authoring_allocation_tests
    SOURCES GuiMemoryAllocationTest.cpp InputBridgeAllocationTest.cpp
    DEPS Nexum::Authoring nexum_test_log nexum_test_allocation_counter)
