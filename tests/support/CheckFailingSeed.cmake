# [0003-CA-02]
# Runs the seeds of a fuzz function whose second seed fails on purpose (FailingSeedTarget.cpp) and checks how the
# run ended (P-0021): with an error, within 30 seconds, and with the name of the seed and the failure written as
# text. On Windows, a dialog would keep the program waiting for a click until the time ran out. A plain CTest test
# cannot check it: on Linux and macOS, std::abort ends the program with a signal, and CTest marks such a program as
# failed whatever its output says.
#
# cmake -DPROGRAM=<path> -DSEEDS=<folder of seeds> -P CheckFailingSeed.cmake

# A script run with -P is outside the project, so it states the version of CMake of the repository itself.
cmake_minimum_required(VERSION 3.28)

execute_process(COMMAND "${PROGRAM}" "${SEEDS}"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE output TIMEOUT 30)

# The result is the exit code, a text such as "Child aborted" when a signal ended the program, or the text of the
# timeout.
if(result MATCHES "timeout")
    message(FATAL_ERROR "the failing seed did not end its test within 30 seconds; on Windows, a dialog may have "
                        "opened:\n${output}")
endif()
if(result EQUAL 0)
    message(FATAL_ERROR "the failing seed did not fail its test:\n${output}")
endif()
if(NOT output MATCHES "running the seed [^\n]*b-fails\\.bin\r?\nthe seed fails on purpose")
    message(FATAL_ERROR "the name of the failing seed or its failure is missing from the output (${result}):\n"
                        "${output}")
endif()

message(STATUS "the failing seed ended its test at once, with the failure as text (${result})")
