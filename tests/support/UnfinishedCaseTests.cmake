# A program that is stopped in the middle of a case, or that crashes in one, has already written the name of that case
# (P-0068, CA-03 of specs/0009-andar/spec.md). The limit of CTest is longer than all the waits of the script together,
# so it only keeps the script itself from hanging.
#
# CMakeLists.txt includes this file. The two tests are here, each with its name written, because the docs check only
# reads the tags of the .cmake files, and takes each one for the test of the command right after it (P-0050).
nexum_add_program(nexum_unfinished_case_program
    SOURCES UnfinishedCaseTest.cpp
    DEPS nexum_test_main doctest::doctest)

# [0009-CA-03]
add_test(NAME nexum_test_main_names_the_case_that_stopped
    COMMAND "${CMAKE_COMMAND}"
        -DPROGRAM=$<TARGET_FILE:nexum_unfinished_case_program>
        -DENDS=stopped
        -P "${CMAKE_CURRENT_SOURCE_DIR}/CheckUnfinishedCase.cmake")
# [0009-CA-03]
add_test(NAME nexum_test_main_names_the_case_that_crashed
    COMMAND "${CMAKE_COMMAND}"
        -DPROGRAM=$<TARGET_FILE:nexum_unfinished_case_program>
        -DENDS=crashed
        -P "${CMAKE_CURRENT_SOURCE_DIR}/CheckUnfinishedCase.cmake")
set_tests_properties(nexum_test_main_names_the_case_that_stopped nexum_test_main_names_the_case_that_crashed PROPERTIES
    TIMEOUT 120)
