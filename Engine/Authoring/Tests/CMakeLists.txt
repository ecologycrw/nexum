# The tests use ImGui only through the single header Nexum/Authoring/Gui.hpp of the module, never by including or
# linking the library themselves (ADR 0049, item 3).

# CA-03, CA-07, CA-08, CA-09, CA-10, CA-14 and CA-15 of slice 5: the shell of the authoring tools, its context of
# ImGui with the files of ImGui turned off, its mark in the log, whose text the top-level CMakeLists.txt sets, the
# panels with the Tools menu and the default arrangement, the arrangement kept in the memory and in a file of a folder
# of the tests, the one choice with the Inspector panel, the input bridge and the draw bridge. The tests of the shell
# share ShellFixture.hpp. The tests of the draw bridge use the real graphics card: a hardware one on the developer's
# computer and a software one on the CI machines. CA-11 of slice 8: the arrangement that each tool chooses, with its
# shares, its panels in the center and on the lower right side and its own file.
nexum_add_tests(nexum_authoring_tests
    SOURCES DrawBridgeTest.cpp InputBridgeTest.cpp InspectorTest.cpp LayoutTest.cpp ToolPanelsTest.cpp
        ToolShellTest.cpp
    DEPS Nexum::Authoring nexum_test_log nexum_test_paths)
target_compile_definitions(nexum_authoring_tests PRIVATE NEXUM_AUTHORING_SHELL_MARK="${nexum_authoring_shell_mark}")

# CA-14 of slice 5: the memory of ImGui is asked through the global new of C++, so the allocation counter sees it,
# and the input bridge and the draw bridge ask for none after the first frames, the draw bridge on the graphics card.
# It is a test program of its own, because the allocation counter replaces the global allocation functions of C++
# for the whole program that links it (tests/architecture/frame_allocations). CA-02 of slice 7: on Windows, it
# runs a second time, with Vulkan hidden, and checks that its device opened on Direct3D 12 (P-0051).
nexum_add_tests(nexum_authoring_allocation_tests
    SOURCES DrawBridgeAllocationTest.cpp GuiMemoryAllocationTest.cpp InputBridgeAllocationTest.cpp
    DEPS Nexum::Authoring nexum_test_log nexum_test_allocation_counter nexum_test_gpu_backend)
include("${PROJECT_SOURCE_DIR}/tests/support/Direct3D12Run.cmake")
nexum_add_direct3d12_run(nexum_authoring_allocation_tests)

# A fuzz target for each reader of outside data: its seeds run here as a test on every system. CA-08 of slice 5:
# the arrangement the shell reads from its file, which a person or another program may change.
nexum_add_fuzz_target(nexum_authoring_layout
    SOURCES LayoutFuzzTest.cpp
    SEEDS "${CMAKE_CURRENT_SOURCE_DIR}/FuzzSeeds/Layout"
    DEPS Nexum::Authoring nexum_test_log)
