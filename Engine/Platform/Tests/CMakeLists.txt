nexum_add_tests(nexum_platform_tests
    SOURCES
        ApplicationTest.cpp
        EnvironmentPathTest.cpp
        FailureReportsTest.cpp
        FileBytesTest.cpp
        FolderListingTest.cpp
        InputTest.cpp
        PathStatusTest.cpp
        PlatformInfoTest.cpp
        PngTest.cpp
        ProgramFolderTest.cpp
        SdlLogRouteTest.cpp
        TextInputTest.cpp
        UserFolderTest.cpp
        VideoSystemTest.cpp
        WaitTest.cpp
        WindowTest.cpp
    DEPS Nexum::Platform Nexum::Time nexum_test_log nexum_test_paths)
# The folder of the program: the test compares it with the program file that the build wrote. The path of an
# environment variable: CTest gives the program a variable with its folder, and one with an empty value, which names
# no path.
target_compile_definitions(nexum_platform_tests PRIVATE
    NEXUM_TEST_PROGRAM_FILE="$<TARGET_FILE:nexum_platform_tests>")
# RUN_SERIAL: it limits the time of a wait of zero, so it runs alone (P-0060).
set_tests_properties(nexum_platform_tests PROPERTIES
    RUN_SERIAL TRUE
    ENVIRONMENT "NEXUM_TEST_ENVIRONMENT_PATH=$<TARGET_FILE_DIR:nexum_platform_tests>;NEXUM_TEST_ENVIRONMENT_EMPTY=")

# CA-03 of slice 2: a file above the limit is refused before any memory is asked for its content. It is a test
# program of its own, because the allocation counter replaces the global allocation functions of C++ for the
# whole program that links it (tests/architecture/frame_allocations).
nexum_add_tests(nexum_platform_file_bytes_allocation_tests
    SOURCES FileBytesAllocationTest.cpp
    DEPS Nexum::Platform nexum_test_allocation_counter nexum_test_paths)

# CA-04 of slice 4: the allocation counter also sees the memory that SDL asks for. A test program of its own, for
# the same reason. CA-15: the title the window already has asks for no memory.
nexum_add_tests(nexum_platform_sdl_memory_tests
    SOURCES SdlMemoryTest.cpp WindowTitleAllocationTest.cpp
    DEPS Nexum::Platform nexum_test_allocation_counter)

# CA-06 of slice 4: the listing of a folder does not follow a symbolic link. On Windows, creating one needs a
# privilege that an account may not have: the program then writes "skipped:", and CTest reports it as skipped, never
# as passed (docs/CONVENTIONS.md, "Testes").
nexum_add_tests(nexum_platform_link_tests
    SOURCES FolderLinkTest.cpp
    DEPS Nexum::Platform nexum_test_paths)
set_tests_properties(nexum_platform_link_tests PROPERTIES SKIP_REGULAR_EXPRESSION "skipped: ")

# A fuzz target for each reader of outside data: its seeds run here as a test on every system.
nexum_add_fuzz_target(nexum_platform_load_png
    SOURCES LoadPngFuzzTest.cpp
    SEEDS "${CMAKE_CURRENT_SOURCE_DIR}/FuzzSeeds/LoadPng"
    DEPS Nexum::Platform)

# CA-12 of slice 1: ReadHiddenLine reads one line of the standard input, without its end and within its limit. The
# program reads from files, as from a pipe, so a script runs it with each input. CMake puts its test launcher only
# in front of the programs of the build, never in front of a script, so the script gets it here, with what the
# launcher sets, such as the leak exceptions of the sanitizer build (cmake/NexumSanitizers.cmake).
nexum_add_program(nexum_platform_hidden_line_program
    SOURCES HiddenLineTest.cpp
    DEPS Nexum::Platform)
add_test(NAME nexum_platform_hidden_line_tests
    COMMAND ${CMAKE_TEST_LAUNCHER} "${CMAKE_COMMAND}"
        -DPROGRAM=$<TARGET_FILE:nexum_platform_hidden_line_program>
        "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/hidden_line_test"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/CheckHiddenLine.cmake")
