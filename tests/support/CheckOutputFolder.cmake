# [0004-CA-02]
# Runs the PNG tests of a test program from an empty folder of its own and checks where their files went (P-0033):
# nothing in the folder the program ran from, and the output folder of the tests, removed before the run, made again
# inside the build folder of the program. Before the helper of Nexum/TestSupport/OutputFolder.hpp, these tests wrote
# in the current folder, and run by hand from the root of the repository they left png_test_output there.
#
# cmake -DPROGRAM=<path> -DOUTPUT_FOLDER=<folder> -DWORK_DIR=<folder> -P CheckOutputFolder.cmake

# A script run with -P is outside the project, so it states the version of CMake of the repository itself.
cmake_minimum_required(VERSION 3.28)

file(REMOVE_RECURSE "${WORK_DIR}" "${OUTPUT_FOLDER}")
file(MAKE_DIRECTORY "${WORK_DIR}")

execute_process(COMMAND "${PROGRAM}" "--source-file=*PngTest.cpp"
    WORKING_DIRECTORY "${WORK_DIR}"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE output TIMEOUT 60)

if(NOT result EQUAL 0)
    message(FATAL_ERROR "the PNG tests failed (${result}):\n${output}")
endif()
# A filter that matches no test would pass without writing anything.
if(NOT output MATCHES "test cases: *([0-9]+)" OR CMAKE_MATCH_1 EQUAL 0)
    message(FATAL_ERROR "no PNG test ran:\n${output}")
endif()
set(ran ${CMAKE_MATCH_1})

file(GLOB_RECURSE left_behind LIST_DIRECTORIES true RELATIVE "${WORK_DIR}" "${WORK_DIR}/*")
if(left_behind)
    list(JOIN left_behind "\n" left_behind)
    message(FATAL_ERROR "the tests wrote in the folder they ran from (${WORK_DIR}):\n${left_behind}")
endif()
if(NOT IS_DIRECTORY "${OUTPUT_FOLDER}")
    message(FATAL_ERROR "the tests did not write in their build folder (${OUTPUT_FOLDER})")
endif()

message(STATUS "${ran} PNG tests ran from another folder and wrote only inside the build folder")
file(REMOVE_RECURSE "${WORK_DIR}")
