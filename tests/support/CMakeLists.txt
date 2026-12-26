# Failures written as text, never as a dialog, by both main functions below (Nexum/TestSupport/FailuresAsText.hpp).
add_library(nexum_test_failures INTERFACE)
target_include_directories(nexum_test_failures INTERFACE Public)

# The main function shared by every test program (cmake/NexumModule.cmake).
add_library(nexum_test_main OBJECT DoctestMain.cpp)
target_link_libraries(nexum_test_main PUBLIC doctest::doctest PRIVATE nexum_test_failures)
# With the real standard headers, doctest can print std::string_view and other standard types when a check fails.
target_compile_definitions(nexum_test_main PUBLIC DOCTEST_CONFIG_USE_STD_HEADERS)
# std::getenv is standard C++, and only MSVC warns about it.
target_compile_definitions(nexum_test_main PRIVATE _CRT_SECURE_NO_WARNINGS)
nexum_apply_defaults(nexum_test_main)

nexum_add_tests(nexum_test_main_tests
    SOURCES DoctestMainTest.cpp)
# The option --case of "scripts/dev.py one" reaches the programs in a variable. With a filter that no case matches, a
# program that obeys it runs none. One that did not read it would run them all, and --case would choose nothing.
add_test(NAME nexum_test_main_takes_the_filter_of_the_environment COMMAND nexum_test_main_tests)
set_tests_properties(nexum_test_main_takes_the_filter_of_the_environment PROPERTIES
    ENVIRONMENT "NEXUM_TEST_CASE=*no case has this name*"
    PASS_REGULAR_EXPRESSION "test cases: +0 \\|")
# [0009-CA-03] A program that is stopped in the middle of a case, or that crashes in one, has already written the name
# of that case (P-0068). The limit of CTest is longer than all the waits of the script together, so it only keeps the
# script itself from hanging.
nexum_add_program(nexum_unfinished_case_program
    SOURCES UnfinishedCaseTest.cpp
    DEPS nexum_test_main doctest::doctest)
foreach(ends stopped crashed)
    add_test(NAME nexum_test_main_names_the_case_that_${ends}
        COMMAND "${CMAKE_COMMAND}"
            -DPROGRAM=$<TARGET_FILE:nexum_unfinished_case_program>
            -DENDS=${ends}
            -P "${CMAKE_CURRENT_SOURCE_DIR}/CheckUnfinishedCase.cmake")
    set_tests_properties(nexum_test_main_names_the_case_that_${ends} PROPERTIES TIMEOUT 120)
endforeach()

# A log output in memory, for the tests that check what reaches the log (Nexum/TestSupport/MemoryLogSink.hpp).
# It came from the third copy of the same class in the tests (docs/CONVENTIONS.md, "Regra de três").
add_library(nexum_test_log INTERFACE)
target_include_directories(nexum_test_log INTERFACE Public)
target_link_libraries(nexum_test_log INTERFACE Nexum::Debug)

# The paths of the tests. A path in UTF-8, for the tests that check the exact text of a refusal that names a file
# (Nexum/TestSupport/Utf8Path.hpp), which came from the fourth copy of the same function in the tests
# (docs/CONVENTIONS.md, "Regra de três"). And the folders where the tests write their files, inside the build folder
# of each test program (Nexum/TestSupport/OutputFolder.hpp, P-0033): the folder is the one of the program that links
# this library, the target the property is read on, and not this one.
add_library(nexum_test_paths INTERFACE)
target_include_directories(nexum_test_paths INTERFACE Public)
target_compile_definitions(nexum_test_paths INTERFACE NEXUM_TEST_BUILD_FOLDER="$<TARGET_PROPERTY:BINARY_DIR>")

# The GPU backend that a run of a test program asks its device to open on, for the second run, with Direct3D 12, of
# the test programs of the memory of the frames that use the graphics card (Nexum/TestSupport/ExpectedGpuBackend.hpp
# and Direct3D12Run.cmake, P-0051).
add_library(nexum_test_gpu_backend INTERFACE)
target_include_directories(nexum_test_gpu_backend INTERFACE Public)
target_link_libraries(nexum_test_gpu_backend INTERFACE Nexum::Platform Nexum::Render)

# The main function of a fuzz target built as a normal test: it runs the target once on each of its seeds
# (cmake/NexumFuzzing.cmake).
add_library(nexum_fuzz_seed_main OBJECT FuzzSeedMain.cpp)
target_link_libraries(nexum_fuzz_seed_main PRIVATE nexum_test_failures)
nexum_apply_defaults(nexum_fuzz_seed_main)

# A seed that fails ends its test at once, with the failure as text and no dialog (specs/0003-importador/spec.md,
# CA-02; P-0021). The program runs from a script, because CTest cannot accept a program ended by a signal, and it is
# not a fuzz target of nexum_add_fuzz_target, so the fuzzing of the CI never runs it. The limit of the script is
# 30 seconds; the one of CTest only keeps the script itself from hanging.
nexum_add_program(nexum_failing_seed_program
    SOURCES FailingSeedTarget.cpp
    DEPS nexum_fuzz_seed_main)
add_test(NAME nexum_failing_seed_ends_its_test_at_once
    COMMAND "${CMAKE_COMMAND}"
        -DPROGRAM=$<TARGET_FILE:nexum_failing_seed_program>
        "-DSEEDS=${CMAKE_CURRENT_SOURCE_DIR}/FuzzSeeds/FailingSeed"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/CheckFailingSeed.cmake")
set_tests_properties(nexum_failing_seed_ends_its_test_at_once PROPERTIES TIMEOUT 60)

# A test program run from another folder writes its files inside its build folder, and nothing in the folder it runs
# from (specs/0004-visualizador/spec.md, CA-02). It runs the PNG tests of Engine/Platform, which write in
# png_test_output, from a folder of its own. The two runs of those tests use the same folders, so they never run at
# the same time (RESOURCE_LOCK). The script gets the test launcher of CMake, as in Engine/Platform/Tests, because
# CMake puts it only in front of the programs of the build.
set(output_folder_lock nexum_png_test_output)
add_test(NAME nexum_test_output_stays_in_the_build_folder
    COMMAND ${CMAKE_TEST_LAUNCHER} "${CMAKE_COMMAND}"
        -DPROGRAM=$<TARGET_FILE:nexum_platform_tests>
        "-DOUTPUT_FOLDER=$<TARGET_PROPERTY:nexum_platform_tests,BINARY_DIR>/png_test_output"
        "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/output_folder_test"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/CheckOutputFolder.cmake")
set_tests_properties(nexum_test_output_stays_in_the_build_folder PROPERTIES RESOURCE_LOCK ${output_folder_lock})
set_tests_properties(nexum_platform_tests DIRECTORY "${PROJECT_SOURCE_DIR}/Engine/Platform/Tests"
    PROPERTIES RESOURCE_LOCK ${output_folder_lock})
