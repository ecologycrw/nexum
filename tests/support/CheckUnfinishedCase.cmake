# Runs a case that does not reach its end (UnfinishedCaseTest.cpp), after one that does, and checks what the program
# had already written: the name and the file of each case, before it started, and the text of the case that ended
# (P-0068, CA-03 of specs/0009-andar/spec.md). With ENDS=stopped, the program is stopped in the middle of the case, as
# CTest does with a test that hangs. With ENDS=crashed, the case crashes and doctest says nothing about it. A plain
# CTest test cannot check either: both ends are failures, whatever the output says.
#
# cmake -DPROGRAM=<path> -DENDS=<stopped|crashed> -P CheckUnfinishedCase.cmake

# A script run with -P is outside the project, so it states the version of CMake of the repository itself.
cmake_minimum_required(VERSION 3.28)

# The option --case of "scripts/dev.py one" reaches this script too, and would choose other cases.
unset(ENV{NEXUM_TEST_CASE})

if(ENDS STREQUAL "stopped")
    set(case "a case that waits to be stopped")
    # On a busy computer, the program can be stopped before the case starts. It then runs again, with more time.
    set(limits 1 2 4 8 16 32)
elseif(ENDS STREQUAL "crashed")
    set(case "a case that crashes without a report")
    set(limits 60)
else()
    message(FATAL_ERROR "ENDS is stopped or crashed, and not \"${ENDS}\"")
endif()

foreach(limit IN LISTS limits)
    # At the limit, CMake ends the program, so it does not stay behind.
    execute_process(COMMAND "${PROGRAM}" "--test-case=a case that ends,${case}"
        RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT ${limit})
    if(errors MATCHES "the case started")
        break()
    endif()
endforeach()
set(seen "the program ended with \"${result}\", with this output:\n${output}\nand this error output:\n${errors}")

if(NOT errors MATCHES "the case started")
    message(FATAL_ERROR "\"${case}\" did not start; ${seen}")
endif()
# The result is the exit code, a text such as "Subprocess aborted" when a signal ended the program, or the text of
# the timeout.
if(ENDS STREQUAL "stopped" AND NOT result MATCHES "timeout")
    message(FATAL_ERROR "the program was not stopped in the middle of the case; ${seen}")
endif()
if(ENDS STREQUAL "crashed" AND (result MATCHES "timeout" OR result EQUAL 0))
    message(FATAL_ERROR "the case did not crash at once; on Windows, a dialog may have opened; ${seen}")
endif()
# With a report of doctest, the name could have come from it, and not from before the case.
if(output MATCHES "\\[doctest\\] test cases:|TEST CASE:")
    message(FATAL_ERROR "doctest reported the end of the case, so this run proves nothing; ${seen}")
endif()

set(file "\\(UnfinishedCaseTest\\.cpp\\)\r?\n")
string(CONCAT expected
    "running the case a case that ends ${file}"
    "the text of the case that ended\r?\n"
    "running the case ${case} ${file}$")
if(NOT output MATCHES "${expected}")
    message(FATAL_ERROR "the name of the case that did not end is not the last line of the output; ${seen}")
endif()

message(STATUS "\"${case}\" did not reach its end (${result}), and its name was already in the output")
