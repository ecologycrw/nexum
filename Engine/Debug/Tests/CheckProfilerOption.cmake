# Runs the check of the profiler option (Engine/Debug/ProfilerOption.cmake) with the values given on the command
# line, the same check the root CMakeLists.txt runs before project():
#
#     cmake -DPROFILER=ON -DAUTHORING=OFF -P CheckProfilerOption.cmake
#
# A refused combination ends the script with the error of the check. An accepted one writes a line saying so.

# A script run with -P is outside the project, so it states the version of CMake of the repository itself.
cmake_minimum_required(VERSION 3.28)

include("${CMAKE_CURRENT_LIST_DIR}/../ProfilerOption.cmake")
nexum_check_profiler_option("${PROFILER}" "${AUTHORING}")
message(STATUS "The profiler option was accepted: NEXUM_PROFILER=${PROFILER}, NEXUM_AUTHORING=${AUTHORING}")
