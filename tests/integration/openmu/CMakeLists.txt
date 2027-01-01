# CA-14 of specs/0001-rede-ate-o-mundo/spec.md: MuClient against a real OpenMU without modifications, the test
# server of compose.yaml. The tests run only when NEXUM_OPENMU_ADDRESS names its Connect Server; without it, as in
# the CI, CTest reports them as skipped (TD-0034). With the server up, the label "openmu" runs only them, in about
# 6 minutes, one at a time; the walk also needs the cache of the developer, in NEXUM_REAL_CACHE:
#
#   docker compose -f tests/integration/openmu/compose.yaml up -d
#   $env:NEXUM_OPENMU_ADDRESS = "127.0.0.1:44406"
#   $env:NEXUM_REAL_CACHE = (Resolve-Path cache\mu).Path
#   py scripts/dev.py one --label openmu
#
# The accounts are the public test accounts of the -demo mode: the password of each one is its name. MuClient reads
# the password from a file of test values, as through a pipe, like the other MuClient tests.
set(openmu_test_dir "${CMAKE_CURRENT_BINARY_DIR}/openmu_test")
file(MAKE_DIRECTORY "${openmu_test_dir}")
file(CONFIGURE OUTPUT "${openmu_test_dir}/test0-password.txt" CONTENT "test0\n" NEWLINE_STYLE LF)
set(wrong_password "not-the-password")
file(CONFIGURE OUTPUT "${openmu_test_dir}/wrong-password.txt" CONTENT "${wrong_password}\n" NEWLINE_STYLE LF)

# openmu_add_session_test(name arguments exit_code patterns input [ABSENT texts...])
#
# Runs MuClient with --connect to the test server, the arguments and the password in the input file, and checks the
# exit code, every pattern of the output and the texts it must not have. The lists are joined with $<SEMICOLON>, so
# each one reaches the script as a single argument. The tests take the server one at a time (RESOURCE_LOCK).
function(openmu_add_session_test name arguments exit_code patterns input)
    cmake_parse_arguments(PARSE_ARGV 5 run "" "" "ABSENT")
    list(JOIN arguments "$<SEMICOLON>" joined_arguments)
    list(JOIN patterns "$<SEMICOLON>" joined_patterns)
    list(JOIN run_ABSENT "$<SEMICOLON>" joined_absent)
    add_test(NAME ${name}
        COMMAND ${CMAKE_TEST_LAUNCHER} "${CMAKE_COMMAND}"
            "-DCLIENT_RUN_CHECK=${PROJECT_SOURCE_DIR}/Games/MuOnline/App/CheckClientRun.cmake"
            -DPROGRAM=$<TARGET_FILE:MuClient>
            "-DARGUMENTS=${joined_arguments}"
            -DEXIT_CODE=${exit_code}
            "-DPATTERNS=${joined_patterns}"
            "-DINPUT=${input}"
            "-DABSENT=${joined_absent}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/CheckOpenMuSession.cmake")
    set_tests_properties(${name} PROPERTIES
        LABELS openmu
        SKIP_REGULAR_EXPRESSION "skipped: NEXUM_OPENMU_ADDRESS"
        RESOURCE_LOCK openmu)
endfunction()

# Three minutes in the world, in the order of section 6 of the protocol spec: the list of servers, the Game Server,
# the login, the character, the entry in the world and the objects in view. The ping goes every 20 seconds from the
# entry in the Game Server (section 8 and the finding of the real sessions, section 4.1), so 180 seconds in the
# world send 9. No line of the log is an error.
set(three_minutes_patterns
    "session: the Connect Server lists [1-9][0-9]* servers"
    "session: connecting to the Game Server at "
    "session: entered the Game Server, version 20404"
    "session: the login was accepted"
    "session: choosing the character "
    "session: in the world"
    "world: the hero 0x0200 is on the map "
    " came into view at "
    "client: stayed in the world as long as --world-seconds asked"
    "client: the session ends: 180 s in the world, pings sent: 9, objects in view: [1-9][0-9]*")
openmu_add_session_test(openmu_muclient_stays_three_minutes_in_the_world "--account;test0;--world-seconds;180" 0
    "${three_minutes_patterns}" "${openmu_test_dir}/test0-password.txt"
    ABSENT "[error]")

# A wrong password: the server refuses the login with the code of section 6.7, and the session ends with its
# meaning, never in the world. The password never reaches the output (CA-12).
openmu_add_session_test(openmu_muclient_reports_a_wrong_password "--account;test1" 1
    "session: the login was refused: invalid password;client: the session ends: never in the world"
    "${openmu_test_dir}/wrong-password.txt"
    ABSENT "${wrong_password}")

# The second part of CA-20 of specs/0008-mapa-em-2d/spec.md, for a short time: 10 seconds in the world in the map tool,
# which opens the map of the character by itself, after the entry in the world, and draws it with the character and
# the objects in view. The maps are those of the cache of the tests of MuClient --authoring --map, written again here by
# muonline_map_test_cache (Games/MuOnline/Tests/MapCacheWriterTest.cpp), whose world1 is the folder of Lorencia, the
# map 0, where test0 starts. The arrangement of the windows goes to a folder of the test, never to the one of the user.
# Only the development build has the tool (INV-19).
if(NEXUM_AUTHORING)
    set(openmu_map_cache "${openmu_test_dir}/map-cache")
    set(openmu_user_folder "${openmu_test_dir}/user")
    file(MAKE_DIRECTORY "${openmu_map_cache}/attributes/world1" "${openmu_map_cache}/attributes/world10"
        "${openmu_map_cache}/attributes/world31" "${openmu_map_cache}/attributes/world40" "${openmu_user_folder}")
    add_test(NAME openmu_map_test_cache_is_written COMMAND muonline_map_test_cache "${openmu_map_cache}")
    set_tests_properties(openmu_map_test_cache_is_written PROPERTIES FIXTURES_SETUP openmu_map_cache)

    set(openmu_lorencia "attributes/world1/terrain1\\.nxcells")
    set(map_tool_patterns
        "map: the map tool opened with a session.*session: in the world.*world: the hero 0x0200 is on the map 0 at .*map: the map ${openmu_lorencia} is open, with 48 x 40 cells.*map: the first frame of the map ${openmu_lorencia} drew the tools with [1-9][0-9]* commands.*client: stayed in the world as long as --world-seconds asked"
        "world: the hero 0x0200 is on the map 0 at .* came into view at "
        "time: [0-9.]+ ticks per second, [0-9.]+ ticks dropped, [1-9][0-9]* frames, mean frame "
        "client: the session ends: 10 s in the world, pings sent: [0-9]+, objects in view: [1-9][0-9]*"
        "authoring: the arrangement of the tools was kept in map-layout\\.ini")
    openmu_add_session_test(openmu_muclient_map_tool
        "--authoring;--map;--cache;${openmu_map_cache};--user-folder;${openmu_user_folder};--account;test0;--world-seconds;10"
        0 "${map_tool_patterns}" "${openmu_test_dir}/test0-password.txt"
        ABSENT "[error];[warning] map;[warning] authoring;stays open")
    set_tests_properties(openmu_muclient_map_tool PROPERTIES FIXTURES_REQUIRED openmu_map_cache)
endif()

# CA-12 of specs/0002-gravacao-e-replay/spec.md: 20 seconds in the world recorded with --record, then replayed with
# --replay and no server, in about 1 minute (RecordAndReplay.cmake has the checks). Only the development build
# records and replays (INV-19).
if(NEXUM_AUTHORING)
    add_test(NAME openmu_muclient_records_and_replays
        COMMAND ${CMAKE_TEST_LAUNCHER} "${CMAKE_COMMAND}"
            "-DCLIENT_RUN_CHECK=${PROJECT_SOURCE_DIR}/Games/MuOnline/App/CheckClientRun.cmake"
            -DPROGRAM=$<TARGET_FILE:MuClient>
            "-DINPUT=${openmu_test_dir}/test0-password.txt"
            "-DRECORDING=${openmu_test_dir}/session.mucap"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/RecordAndReplay.cmake")
    set_tests_properties(openmu_muclient_records_and_replays PROPERTIES
        LABELS openmu
        SKIP_REGULAR_EXPRESSION "skipped: NEXUM_OPENMU_ADDRESS"
        RESOURCE_LOCK openmu)
endif()

# CA-19 of specs/0009-andar/spec.md: the character of test0 walks in the safe zone and out of it, in about 1 minute,
# with no correction and nothing against it in the log of the server, also after the program closed in the middle of a
# path (WalkOnTheServer.cmake has the checks). Before it, openmu_wrong_walk asks for a walk that is wrong on purpose, so
# that server_log.py shows that it sees the warning. The program is of the tests alone: MuClient never asks for that.
# The server has to be the one of compose.yaml, because docker gives its log. Only the development build has --walk.
if(NEXUM_AUTHORING)
    nexum_add_program(openmu_wrong_walk
        SOURCES WrongWalk.cpp
        DEPS MuOnline Nexum::AssetLoading Nexum::Assets Nexum::Platform)
    set(openmu_walk_folder "${openmu_test_dir}/walk")
    file(MAKE_DIRECTORY "${openmu_walk_folder}/user")
    add_test(NAME openmu_muclient_walks
        COMMAND ${CMAKE_TEST_LAUNCHER} "${CMAKE_COMMAND}"
            "-DCLIENT_RUN_CHECK=${PROJECT_SOURCE_DIR}/Games/MuOnline/App/CheckClientRun.cmake"
            -DPROGRAM=$<TARGET_FILE:MuClient>
            -DWRONG_WALK=$<TARGET_FILE:openmu_wrong_walk>
            "-DPYTHON=${Python3_EXECUTABLE}"
            "-DSERVER_LOG=${CMAKE_CURRENT_SOURCE_DIR}/server_log.py"
            "-DINPUT=${openmu_test_dir}/test0-password.txt"
            "-DFOLDER=${openmu_walk_folder}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/WalkOnTheServer.cmake")
    set_tests_properties(openmu_muclient_walks PROPERTIES
        LABELS openmu
        SKIP_REGULAR_EXPRESSION "skipped: NEXUM_OPENMU_ADDRESS;skipped: NEXUM_REAL_CACHE"
        RESOURCE_LOCK openmu)
endif()
