# Walks on the OpenMU test server of compose.yaml and reads what the server says about it
# (specs/0009-andar/spec.md, CA-19). The address of its Connect Server comes from NEXUM_OPENMU_ADDRESS, and the maps,
# from the cache of the developer, in NEXUM_REAL_CACHE: the character only walks on the real cells of Lorencia. Both
# are read when the test runs; without one of them, the script only says so, and CTest reports the test as skipped
# (TD-0034). The steps:
#
# - a walk that is wrong on purpose (WrongWalk.cpp), after which server_log.py has to refuse the log, with the warning
#   of the server. So a log that is not the one of the server, or a warning that changed its words, never passes for a
#   walk without warnings;
# - sessions of MuClient with --walk, in the safe zone and out of it, where every request is confirmed and nothing is
#   corrected. Each one closes while the character walks, and the next one enters the world with it again. The server
#   then says where it stopped, and at least once that has to be before the end of the last walk: the program closed in
#   the middle of a path;
# - server_log.py again, on what came after the wrong walk: nothing against the walk.
#
# cmake -DCLIENT_RUN_CHECK=<CheckClientRun.cmake> -DPROGRAM=<path of MuClient> -DWRONG_WALK=<path of openmu_wrong_walk>
#       -DPYTHON=<path> -DSERVER_LOG=<path of server_log.py> -DINPUT=<file with the password of test0>
#       -DFOLDER=<folder of the test> -P WalkOnTheServer.cmake

# A script run with -P is outside the project, so it states the version of CMake of the repository itself.
cmake_minimum_required(VERSION 3.28)

set(address "$ENV{NEXUM_OPENMU_ADDRESS}")
if(address STREQUAL "")
    message(STATUS "skipped: NEXUM_OPENMU_ADDRESS does not name the Connect Server of an OpenMU test server")
    return()
endif()
file(TO_CMAKE_PATH "$ENV{NEXUM_REAL_CACHE}" cache)
if(cache STREQUAL "")
    message(STATUS "skipped: NEXUM_REAL_CACHE does not name the folder of a cache made by muimport")
    return()
endif()

# The server writes its log from other threads, and docker passes it on: this long after a session, all of it is there.
set(seconds_for_the_log 3)
# Not test0, which walks later, nor test1, whose failed login another test checks.
set(account_of_the_wrong_walk test2)
set(log_before "${FOLDER}/server-log-before.txt")

# Runs server_log.py with the arguments, after the log had time to come. Fails unless it ends with the exit code.
function(read_server_log expected result)
    execute_process(COMMAND "${CMAKE_COMMAND}" -E sleep ${seconds_for_the_log})
    execute_process(COMMAND "${PYTHON}" -I "${SERVER_LOG}" ${ARGN}
        RESULT_VARIABLE code OUTPUT_VARIABLE text ERROR_VARIABLE text)
    if(NOT code STREQUAL "${expected}")
        message(FATAL_ERROR "server_log.py ended with ${code} instead of ${expected}:\n${text}")
    endif()
    message(STATUS "server_log.py ended with ${code}, as expected:\n${text}")
    set(${result} "${text}" PARENT_SCOPE)
endfunction()

read_server_log(0 text --save "${log_before}")
execute_process(COMMAND "${WRONG_WALK}" "${address}" ${account_of_the_wrong_walk} "${cache}"
    RESULT_VARIABLE code OUTPUT_VARIABLE output ERROR_VARIABLE output TIMEOUT 60)
if(NOT code STREQUAL "0")
    message(FATAL_ERROR "the wrong walk ended with ${code}:\n${output}")
endif()
message(STATUS "the server corrected the wrong walk:\n${output}")
read_server_log(1 text --after "${log_before}")
set(warning "\\[Warning\\] [^\n]*Client reported a walk position [^\n]* which is \"?6\\.0\"? tiles away")
if(NOT text MATCHES "${warning}")
    message(FATAL_ERROR "the log was refused, but not for where the wrong walk started:\n${text}")
endif()
read_server_log(0 text --save "${log_before}")

# The walk. The first session has time to leave the safe zone by the east gate, where its last column is 172: the cells
# of the rows 126 to 129 have the attribute 1 up to that column, and no cell of the map has it alone after it. It is so
# in the map of the server, which says who is in the safe zone (Resources/Terrain1.att of OpenMU), and in the one of the
# client, in the cache of the developer. The spec of the .att of the knowledge center says what the values mean and how
# the file of the server is read (specs/0010-chao-em-3d/plan.md, "Fontes da central usadas").
set(EXIT_CODE 0)
set(PATTERNS
    "session: in the world"
    "map: the character goes around 4 points, as --walk asked"
    "client: stayed in the world as long as --world-seconds asked"
    "client: the walk of the hero: cells walked: [1-9][0-9]+, requests sent: [1-9][0-9]*, confirmed: [1-9][0-9]*, shortened: 0, corrected: 0, unanswered: 0, still waiting: [01], corrections of the position: 0")
set(ABSENT "[error]" "was corrected to" "did not answer")
set(cell "\\(([0-9]+, [0-9]+)\\)")
set(last_column_of_the_safe_zone 172)
set(last_end "")
set(closed_on_the_way 0)
set(left_the_safe_zone FALSE)
set(most_sessions 5)
foreach(session RANGE 1 ${most_sessions})
    set(seconds 13)
    if(session EQUAL 1)
        set(seconds 25)
    endif()
    set(ARGUMENTS --authoring --map --cache "${cache}" --user-folder "${FOLDER}/user" --connect "${address}"
        --account test0 --world-seconds ${seconds} --walk 152,132 --walk 152,128 --walk 176,128 --walk 176,140)
    include("${CLIENT_RUN_CHECK}")

    if(NOT output MATCHES "session: the character is on the map 0 at ${cell}")
        message(FATAL_ERROR "the session does not say where the character entered")
    endif()
    set(entered "${CMAKE_MATCH_1}")
    if(session GREATER 1)
        if("${entered}" STREQUAL "${last_end}")
            message(STATUS "the last session closed at the end of a walk, at (${entered})")
        else()
            math(EXPR closed_on_the_way "${closed_on_the_way} + 1")
            message(STATUS "the last session closed on the way to (${last_end}): the server stopped at (${entered})")
        endif()
    endif()
    string(REGEX MATCHALL "the hero\\) walks from ${cell} to ${cell}" walks "${output}")
    foreach(walk IN LISTS walks)
        string(REGEX REPLACE "^.* to ${cell}$" "\\1" last_end "${walk}")
        string(REGEX MATCH "^[0-9]+" column "${last_end}")
        if("${column}" GREATER "${last_column_of_the_safe_zone}")
            set(left_the_safe_zone TRUE)
        endif()
    endforeach()
    # On a server that just started, the character may begin far from the gate.
    if(closed_on_the_way GREATER 0 AND left_the_safe_zone)
        break()
    endif()
endforeach()
if(closed_on_the_way EQUAL 0)
    message(FATAL_ERROR "no session of ${most_sessions} closed in the middle of a path")
endif()
if(NOT left_the_safe_zone)
    message(FATAL_ERROR "the character never left the safe zone")
endif()

read_server_log(0 text --after "${log_before}")
message(STATUS "the character walked in and out of the safe zone, and entered again after closing on the way")
