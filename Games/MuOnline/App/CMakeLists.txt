# The entry point of the game. Today it shows the foundation screen: the test card and the square that walks by
# tick (specs/0000-fundacao/spec.md).
nexum_add_program(MuClient
    SOURCES
        Private/ClientSession.cpp
        Private/ClientStart.cpp
        Private/FoundationApp.cpp
        Private/Main.cpp
        Private/TickWait.cpp
    DEPS MuOnline Nexum::Platform)

# The data files of the game (Games/MuOnline/Data, ADR 0040), copied by the build to the folder data next to MuClient,
# which mounts that folder in the VFS (ADR 0050). Each data file goes in this list, as each source goes in the list of
# its target. MuClient is written in this build folder, with one configuration in each build folder
# (CMakePresets.json); the tests of the viewer below find the data file next to the program.
set(muonline_data_source "${CMAKE_CURRENT_SOURCE_DIR}/../Data")
set(muonline_data_folder "${CMAKE_CURRENT_BINARY_DIR}/data")
set(muonline_data_copies "")
foreach(data_file IN ITEMS characters.json)
    add_custom_command(OUTPUT "${muonline_data_folder}/${data_file}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${muonline_data_folder}"
        COMMAND "${CMAKE_COMMAND}" -E copy "${muonline_data_source}/${data_file}" "${muonline_data_folder}/${data_file}"
        DEPENDS "${muonline_data_source}/${data_file}"
        COMMENT "Copying the data file ${data_file} to the folder data next to MuClient"
        VERBATIM)
    list(APPEND muonline_data_copies "${muonline_data_folder}/${data_file}")
endforeach()
add_custom_target(muonline_data DEPENDS ${muonline_data_copies})
add_dependencies(MuClient muonline_data)

# The player build never carries the authoring mode (INV-19). NEXUM_AUTHORING comes from the preset. The capture
# of the proof scene (--capture, CA-07), the recording and the replay of a session (--record and --replay, CA-08
# of slice 2), the model viewer (--authoring, CA-15 of slice 4) with its capture (--capture --authoring, CA-18), the
# map tool (--authoring --map, CA-15 of slice 8) with its capture (--capture --authoring --map, CA-17), and the window
# and the files of the authoring tools (ToolWindow and ToolFiles, slice 8) are compiled only into the development build.
target_compile_definitions(MuClient PRIVATE NEXUM_AUTHORING_ENABLED=$<BOOL:${NEXUM_AUTHORING}>)
if(NEXUM_AUTHORING)
    target_sources(MuClient PRIVATE Private/MapApp.cpp Private/ProofCapture.cpp Private/RecordingTools.cpp
        Private/ToolFiles.cpp Private/ToolWindow.cpp Private/ViewerApp.cpp)
endif()

string(REPLACE "." "\\." version_pattern "${PROJECT_VERSION}")
add_test(NAME muclient_reports_its_version COMMAND MuClient --version)
set_tests_properties(muclient_reports_its_version PROPERTIES
    PASS_REGULAR_EXPRESSION "^MuClient ${version_pattern} \\(Nexum ${version_pattern}, Nexum GridRpg ${version_pattern}\\)")

if(NEXUM_AUTHORING)
    set(expected_build_kind "development build")
else()
    set(expected_build_kind "player build")
endif()
add_test(NAME muclient_reports_the_build_kind COMMAND MuClient --version)
set_tests_properties(muclient_reports_the_build_kind PROPERTIES PASS_REGULAR_EXPRESSION "${expected_build_kind}")

# CA-19 of slice 4 and CA-03 of slice 5: the marks of the authoring mode, that of the model viewer
# (muonline_authoring_mark, in the CMakeLists.txt of the module) and that of the shell of the authoring tools
# (nexum_authoring_shell_mark, in the main CMakeLists.txt), are in the bytes of the MuClient of the development
# build, and never in those of the player build (INV-19). The usage of the command line, which every build has, is
# the control of the reading.
if(NEXUM_AUTHORING)
    set(expected_authoring_mark present)
else()
    set(expected_authoring_mark absent)
endif()
add_test(NAME muclient_has_the_authoring_mark_only_in_the_development_build
    COMMAND "${CMAKE_COMMAND}"
        -DPROGRAM=$<TARGET_FILE:MuClient>
        "-DMARKS=${muonline_authoring_mark}$<SEMICOLON>${nexum_authoring_shell_mark}"
        "-DCONTROL=Usage: MuClient"
        -DEXPECTED=${expected_authoring_mark}
        -P "${CMAKE_CURRENT_SOURCE_DIR}/../Tests/CheckAuthoringMark.cmake")

add_test(NAME muclient_refuses_unknown_arguments COMMAND MuClient --unknown)
set_tests_properties(muclient_refuses_unknown_arguments PROPERTIES WILL_FAIL TRUE)

# The folders of OWN_USER_FOLDER, below, one for each test.
set(muclient_user_folders "${CMAKE_CURRENT_BINARY_DIR}/user_folders")

# muclient_add_run_test(name arguments exit_code patterns [OWN_USER_FOLDER] [INPUT file] [ABSENT texts...]
#                       [ONCE texts...])
#
# Runs MuClient with the arguments, and checks the exit code and every pattern of the output. With INPUT, MuClient
# reads that file as its standard input; ABSENT lists texts the output must not have, and ONCE, texts it must have
# exactly once. The lists are joined with $<SEMICOLON>, so each one reaches the script as a single argument.
#
# With OWN_USER_FOLDER, the arguments also get --user-folder, with a folder that only this test has. The tools write
# the file of their arrangement there at their end, and the tests run at the same time (docs/CONVENTIONS.md, "Testes"):
# in one folder, two programs that end together would write the same file, and one of them would warn about it.
#
# CMake puts its test launcher only in front of the programs of the build, never in front of a script. The
# script gets it here, so MuClient runs with what the launcher sets, such as the leak exceptions of the
# sanitizer build (cmake/NexumSanitizers.cmake).
function(muclient_add_run_test name arguments exit_code patterns)
    cmake_parse_arguments(PARSE_ARGV 4 run "OWN_USER_FOLDER" "INPUT" "ABSENT;ONCE")
    if(run_OWN_USER_FOLDER)
        file(MAKE_DIRECTORY "${muclient_user_folders}/${name}")
        list(APPEND arguments --user-folder "${muclient_user_folders}/${name}")
    endif()
    list(JOIN arguments "$<SEMICOLON>" joined_arguments)
    list(JOIN patterns "$<SEMICOLON>" joined_patterns)
    list(JOIN run_ABSENT "$<SEMICOLON>" joined_absent)
    list(JOIN run_ONCE "$<SEMICOLON>" joined_once)
    add_test(NAME ${name}
        COMMAND ${CMAKE_TEST_LAUNCHER} "${CMAKE_COMMAND}"
            -DPROGRAM=$<TARGET_FILE:MuClient>
            "-DARGUMENTS=${joined_arguments}"
            -DEXIT_CODE=${exit_code}
            "-DPATTERNS=${joined_patterns}"
            "-DINPUT=${run_INPUT}"
            "-DABSENT=${joined_absent}"
            "-DONCE=${joined_once}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/CheckClientRun.cmake")
endfunction()

# CA-16 of slice 4: the GPU starts before the window, which opens hidden and appears only with its first frame ready:
# after drawing it, when the GPU backend draws into a hidden window, or just before sending it, when the backend
# does not, as Vulkan on Windows. The pattern checks the order of the lines of the log, and takes either way.
set(first_frame_order
    "render: GPU backend .*platform: opened the window hidden, until its first frame is ready.*(render: drew the first frame into the hidden window.*platform: showed the window with its first frame|render: the GPU backend draws nothing into a hidden window.*platform: showed the window.*render: drew the first frame into the shown window)")

# CA-05 of slice 9: at the end, however the program ends, each of the three windows writes to the log one line, once,
# with the times of all its frames: here with the frames of --frames, at the end of a replay and after one that differs
# from its recording. The numbers are checked in muonline_tests (Tests/TickReportsTest.cpp), and Esc and the other ways
# to end, in Tests/WindowRunSummaryTest.cpp and Tests/MapSessionTest.cpp.
set(run_summary_start "time: the whole run: ")
set(run_summary_times
    "mean frame [0-9.]+ ms, worst 1% of the reports from [0-9.]+ to [0-9.]+ ms, longest frame [0-9.]+ ms, [0-9.]+ ticks dropped")
set(run_summary "${run_summary_start}[1-9][0-9]* frames, ${run_summary_times}")

# CA-10 and CA-06: the window opens, shows 300 frames and closes by itself with success, and the log names the
# GPU backend and the graphics card. On Linux, the tests run inside the virtual X11 server (docs/setup/DEV.md),
# and the window must open on X11.
set(frames_patterns "render: GPU backend (vulkan|direct3d12|metal) on .;client: drew 300 frames;${first_frame_order}")
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    list(APPEND frames_patterns "platform: video driver x11")
endif()
# [0004-CA-16] [0009-CA-05]
muclient_add_run_test(muclient_draws_300_frames_and_closes "--frames;300" 0
    "${frames_patterns};${run_summary_start}300 frames, ${run_summary_times}"
    ONCE "${run_summary_start}")

# CA-06: on Windows, when Vulkan is missing, the default order falls to Direct3D 12. The Vulkan loader finds no
# driver when its list of drivers names only a file that does not exist, so Vulkan cannot start in this test.
if(WIN32)
    # [0004-CA-16]
    muclient_add_run_test(muclient_falls_back_to_direct3d12_without_vulkan "--frames;30" 0
        "render: GPU backend direct3d12 on .;client: drew 30 frames;${first_frame_order}")
    set(no_vulkan_driver "${CMAKE_CURRENT_BINARY_DIR}/no-vulkan-driver/none.json")
    set_tests_properties(muclient_falls_back_to_direct3d12_without_vulkan PROPERTIES
        ENVIRONMENT "VK_DRIVER_FILES=${no_vulkan_driver};VK_ICD_FILENAMES=${no_vulkan_driver}")
endif()

# The command line is read before anything starts (INV-12): a value it cannot read ends the program with the
# reason and the usage.
muclient_add_run_test(muclient_refuses_an_unknown_gpu_driver "--gpu-driver;glide" 2
    "unknown GPU driver 'glide'.;Usage: MuClient")
muclient_add_run_test(muclient_refuses_zero_frames "--frames;0" 2
    "--frames needs a whole number from 1 to 4294967295, not '0';Usage: MuClient")

# CA-12 of slice 1: with --connect, the password is typed in the terminal, never given on the command line, and it
# never reaches the output. These tests give it through files of test values, as through a pipe, and the Connect
# Server is a closed port of this computer, so the session ends with the reason before any login. The window opens
# as in the tests above.
set(online_test_dir "${CMAKE_CURRENT_BINARY_DIR}/online_test")
file(MAKE_DIRECTORY "${online_test_dir}")
# 20 bytes, the longest password the login holds (section 6.6 of the protocol spec), with the "\r\n" of a Windows
# terminal, which is not part of it. file(CONFIGURE) writes the same ends of line on every system.
set(longest_password "pw-of-twenty-bytes-x")
file(CONFIGURE OUTPUT "${online_test_dir}/longest-password.txt" CONTENT "${longest_password}\n"
    NEWLINE_STYLE CRLF)
file(CONFIGURE OUTPUT "${online_test_dir}/password-too-long.txt" CONTENT "${longest_password}y\n"
    NEWLINE_STYLE LF)
file(WRITE "${online_test_dir}/no-password.txt" "")
set(online_arguments "--connect;127.0.0.1:1;--account;tester")
set(closed_server_patterns
    "Password of the account tester: "
    "session: connecting to the Connect Server at 127\\.0\\.0\\.1:1"
    "client: the session ends: never in the world, pings sent: 0")
muclient_add_run_test(muclient_reads_the_password_and_reports_a_closed_connect_server "${online_arguments}" 1
    "${closed_server_patterns}"
    INPUT "${online_test_dir}/longest-password.txt"
    ABSENT "${longest_password}")
muclient_add_run_test(muclient_refuses_a_password_too_long_for_the_login "${online_arguments}" 1
    "MuClient: the password has more than 20 bytes"
    INPUT "${online_test_dir}/password-too-long.txt"
    ABSENT "${longest_password}")
muclient_add_run_test(muclient_refuses_an_input_without_a_password "${online_arguments}" 1
    "MuClient: could not read the password: the input ended before a line was typed"
    INPUT "${online_test_dir}/no-password.txt")
muclient_add_run_test(muclient_never_takes_the_password_from_the_command_line
    "${online_arguments};--password;secret" 2
    "unknown option '--password';Usage: MuClient")

# CA-07: the development build writes the proof scene without a window, on every CI system; the comparison with
# the approved image is in tests/visual. The player build refuses --capture (INV-19).
if(NEXUM_AUTHORING)
    muclient_add_run_test(muclient_captures_the_proof_scene
        "--capture;${CMAKE_CURRENT_BINARY_DIR}/capture_test/proof-scene.png" 0
        "render: GPU backend (vulkan|direct3d12|metal) on .;client: wrote the proof scene to .*proof-scene.png")
    muclient_add_run_test(muclient_reports_a_capture_it_cannot_write
        "--capture;${CMAKE_CURRENT_BINARY_DIR}/capture_test/missing/proof-scene.png" 1
        "client: could not capture the proof scene: .*PNG file")
    # The folder of the capture exists before the tests run; its "missing" subfolder never does.
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/capture_test")
else()
    muclient_add_run_test(muclient_player_build_refuses_capture "--capture;proof-scene.png" 2
        "--capture exists only in the development build;Usage: MuClient")
endif()

# CA-15 of slice 4: the model viewer, only in the development build. A cache of the test, written by
# muonline_viewer_test_cache (Tests/ViewerTestCache.hpp), has the model test/model: a square with its texture, a
# triangle whose texture the cache does not have, one whose texture has a name that would leave its folder, and one
# with the prefix hid; the model test/broken, which is not valid; and its index. The viewer opens it, loads it on a
# worker and draws it, with the textures looked for in the folder of the model or in those of --textures, in their
# order. The model is found before the window opens, and a command line that the viewer cannot use ends with 2. The
# player build refuses the options of the viewer (INV-19). Since slice 5, the window has the tools of the viewer,
# which keep the arrangement of their windows in the folder of --user-folder, here a folder of the build, so the
# tests never touch the user folder of the developer.
if(NEXUM_AUTHORING)
    set(viewer_test_dir "${CMAKE_CURRENT_BINARY_DIR}/viewer_test")
    set(viewer_cache "${viewer_test_dir}/cache")
    file(MAKE_DIRECTORY "${viewer_cache}/models/test" "${viewer_cache}/textures/test" "${viewer_cache}/textures/player"
        "${viewer_cache}/textures/monster" "${viewer_cache}/textures/skill")
    add_test(NAME muclient_viewer_test_cache_is_written
        COMMAND muonline_viewer_test_cache "${viewer_cache}")
    set_tests_properties(muclient_viewer_test_cache_is_written PROPERTIES FIXTURES_SETUP muclient_viewer_cache)

    set(viewer_arguments "--authoring;--cache;${viewer_cache};--model;test/model;--frames;150")
    set(viewer_patterns
        "viewer: loading the model test/model, with its textures looked for in textures/test"
        "viewer: ${muonline_authoring_mark}"
        "authoring: ${nexum_authoring_shell_mark}"
        "viewer: loaded the model test/model in [0-9]+ ms: 3 of 4 meshes drawn, 1 textures, 1 clips"
        "viewer: the texture missing\\.jpg of the model test/model is not in the cache, so its meshes show the checkerboard: looked for textures/test/missing\\.jpg\\.ktx2"
        "viewer: the texture sub/outside\\.jpg of the model test/model is not in the cache, so its meshes show the checkerboard: there was no name to look for"
        # CA-11 of slice 6: the first frame has the tools over the model, and the line counts only the scene, without
        # the commands of the overlay (P-0047).
        "viewer: the first frame of the model drew 3 meshes with 4 triangles"
        # CA-13 of slice 5: the title is given once, before the first frame, and the ticks of the clip that plays do
        # not change it: the window still has it at the end.
        "viewer: after [1-9][0-9]* ticks, the window has the title 'Nexum: model viewer'"
        "client: drew 150 frames, as --frames asked"
        "${first_frame_order}")
    # [0004-CA-16] [0005-CA-13] [0006-CA-11] [0009-CA-05]
    muclient_add_run_test(muclient_opens_the_model_viewer "${viewer_arguments}" 0
        "${viewer_patterns};${run_summary_start}150 frames, ${run_summary_times}"
        OWN_USER_FOLDER
        ABSENT "[error];the texture hidden"
        ONCE "${run_summary_start}")
    set(viewer_folders_patterns
        "viewer: loading the model test/model, with its textures looked for in textures/other, then textures/test"
        "viewer: loaded the model test/model in [0-9]+ ms: 3 of 4 meshes drawn, 1 textures, 1 clips"
        "viewer: the texture missing\\.jpg of the model test/model is not in the cache, so its meshes show the checkerboard: looked for textures/other/missing\\.jpg\\.ktx2 and textures/test/missing\\.jpg\\.ktx2"
        "client: drew 150 frames, as --frames asked")
    muclient_add_run_test(muclient_viewer_looks_in_the_folders_of_textures_in_their_order
        "${viewer_arguments};--textures;other;--textures;Test" 0 "${viewer_folders_patterns}"
        OWN_USER_FOLDER
        ABSENT "[error];the texture skin")
    set(viewer_other_patterns
        "viewer: loaded the model test/model in [0-9]+ ms: 3 of 4 meshes drawn, 0 textures, 1 clips"
        "viewer: the texture skin\\.jpg of the model test/model is not in the cache, so its meshes show the checkerboard: looked for textures/other/skin\\.jpg\\.ktx2")
    muclient_add_run_test(muclient_viewer_looks_only_in_the_folders_of_textures_given
        "${viewer_arguments};--textures;other" 0 "${viewer_other_patterns}"
        OWN_USER_FOLDER
        ABSENT "[error]")
    set_tests_properties(muclient_opens_the_model_viewer muclient_viewer_looks_in_the_folders_of_textures_in_their_order
        muclient_viewer_looks_only_in_the_folders_of_textures_given PROPERTIES FIXTURES_REQUIRED muclient_viewer_cache)

    muclient_add_run_test(muclient_viewer_ends_without_a_window_for_a_model_not_in_the_cache
        "--authoring;--cache;${viewer_cache};--model;test/missing" 1
        "client: the model test/missing is not in the cache .*cache: the file models/test/missing\\.nxmodel does not exist"
        ABSENT "video driver")
    set_tests_properties(muclient_viewer_ends_without_a_window_for_a_model_not_in_the_cache PROPERTIES
        FIXTURES_REQUIRED muclient_viewer_cache)
    muclient_add_run_test(muclient_viewer_ends_without_a_window_for_a_cache_that_does_not_exist
        "--authoring;--cache;${viewer_test_dir}/missing;--model;test/model" 1
        "client: could not open the cache .*missing: it does not exist"
        ABSENT "video driver")

    # CA-13 of slice 5: without --model, the viewer opens without a model: the window shows only its background, and
    # nothing loads. The folders of --textures wait for the models opened while it runs.
    set(viewer_empty_patterns
        "viewer: ${muonline_authoring_mark}"
        "viewer: the viewer opened without a model"
        "client: drew 30 frames, as --frames asked"
        "${first_frame_order}")
    # [0005-CA-13]
    muclient_add_run_test(muclient_viewer_opens_without_a_model
        "--authoring;--cache;${viewer_cache};--textures;test;--frames;30" 0
        "${viewer_empty_patterns}"
        OWN_USER_FOLDER
        ABSENT "[error];loading the model;the first frame of the model")
    set_tests_properties(muclient_viewer_opens_without_a_model PROPERTIES FIXTURES_REQUIRED muclient_viewer_cache)

    # The data file of the characters and of the monsters (the plan of slice 6, "O arquivo de dados"): the viewer
    # reads it once, before the first frame, through the VFS, from the folder data next to MuClient, where the build
    # copied it. MuClient runs from another folder, so a folder of the program that came from the current folder
    # would not have it. A file of the cache takes the place of a data file of the same name, as the VFS puts the
    # converted content over the game's own: a cache with a cut characters.json leaves the viewer open, with the
    # reason in the log. The tests of muonline_tests (Tests/ViewerCharactersFileTest.cpp) check the file that is
    # missing and the one too large.
    # [0006-CA-04]
    muclient_add_run_test(muclient_viewer_reads_the_data_file_next_to_it
        "--authoring;--cache;${viewer_cache};--frames;30" 0
        "viewer: read the data of the characters from characters\\.json: 16 actions of the player, 7 classes, 17 monster models and 20 monsters;client: drew 30 frames, as --frames asked"
        OWN_USER_FOLDER
        ABSENT "[error];the viewer has no data")
    set(cut_data_cache "${viewer_test_dir}/cut-data-cache")
    file(MAKE_DIRECTORY "${cut_data_cache}")
    file(WRITE "${cut_data_cache}/characters.json" "{\n  \"format\": 1,\n  \"player\": { \"model\": \"player/pla")
    # [0006-CA-08]
    muclient_add_run_test(muclient_viewer_stays_open_with_a_cut_data_file
        "--authoring;--cache;${cut_data_cache};--frames;30" 0
        "\\[warning\\] viewer: the viewer has no data of the characters and of the monsters: the file characters\\.json is not valid: the text ends in the middle of the value, at line 3, column 35;viewer: the viewer opened without a model;client: drew 30 frames, as --frames asked"
        OWN_USER_FOLDER
        ABSENT "[error];read the data of the characters")
    set_tests_properties(muclient_viewer_reads_the_data_file_next_to_it muclient_viewer_stays_open_with_a_cut_data_file
        PROPERTIES WORKING_DIRECTORY "${viewer_test_dir}")
    set_tests_properties(muclient_viewer_reads_the_data_file_next_to_it PROPERTIES
        FIXTURES_REQUIRED muclient_viewer_cache)

    # CA-08 of slice 5: the tools keep the arrangement of their windows in the folder of --user-folder: a run without
    # the file opens them in the default arrangement and writes the file after its last frame, and the next run
    # reads it before its first frame, both without a warning of the shell. A file that is not an arrangement
    # leaves the default arrangement, and so does a folder where the file cannot be written, each with a warning
    # and without changing the exit code. Each run starts its folder as the test needs it, because a run writes
    # the file at its end.
    set(layout_dir "${viewer_test_dir}/layout")
    set(layout_kept "${layout_dir}/kept")
    set(layout_bad "${layout_dir}/not-an-arrangement")
    file(MAKE_DIRECTORY "${layout_kept}" "${layout_bad}")
    file(WRITE "${layout_dir}/not-an-arrangement.ini" "This is not an arrangement.\n")
    set(layout_file "authoring-layout\\.ini")
    set(layout_kept_line "authoring: the arrangement of the tools was kept in ${layout_file}")
    set(layout_read_line "authoring: the tools open in the arrangement of ${layout_file}")
    add_test(NAME muclient_layout_folder_starts_without_the_file
        COMMAND "${CMAKE_COMMAND}" -E rm -f "${layout_kept}/authoring-layout.ini")
    set_tests_properties(muclient_layout_folder_starts_without_the_file PROPERTIES
        FIXTURES_SETUP muclient_layout_without_file)
    # [0005-CA-08]
    muclient_add_run_test(muclient_viewer_writes_the_arrangement_of_its_tools
        "--authoring;--cache;${viewer_cache};--frames;30;--user-folder;${layout_kept}" 0
        "authoring: ${nexum_authoring_shell_mark};${layout_kept_line}"
        ABSENT "[error];[warning] authoring;the tools open in the arrangement of")
    set_tests_properties(muclient_viewer_writes_the_arrangement_of_its_tools PROPERTIES
        FIXTURES_REQUIRED "muclient_viewer_cache;muclient_layout_without_file"
        FIXTURES_SETUP muclient_layout_kept)
    # [0005-CA-08]
    muclient_add_run_test(muclient_viewer_reads_the_arrangement_of_its_tools
        "--authoring;--cache;${viewer_cache};--frames;30;--user-folder;${layout_kept}" 0
        "${layout_read_line};${layout_kept_line}"
        ABSENT "[error];[warning] authoring")
    set_tests_properties(muclient_viewer_reads_the_arrangement_of_its_tools PROPERTIES
        FIXTURES_REQUIRED "muclient_viewer_cache;muclient_layout_kept")
    add_test(NAME muclient_layout_folder_gets_a_file_that_is_not_an_arrangement
        COMMAND "${CMAKE_COMMAND}" -E copy
            "${layout_dir}/not-an-arrangement.ini" "${layout_bad}/authoring-layout.ini")
    set_tests_properties(muclient_layout_folder_gets_a_file_that_is_not_an_arrangement PROPERTIES
        FIXTURES_SETUP muclient_layout_not_an_arrangement)
    # [0005-CA-08]
    muclient_add_run_test(muclient_viewer_leaves_out_a_file_that_is_not_an_arrangement
        "--authoring;--cache;${viewer_cache};--frames;30;--user-folder;${layout_bad}" 0
        "authoring: the tools open in the default arrangement: ${layout_file} was left out, because the arrangement does not start with the line ;${layout_kept_line}"
        ABSENT "[error];the tools open in the arrangement of")
    set_tests_properties(muclient_viewer_leaves_out_a_file_that_is_not_an_arrangement PROPERTIES
        FIXTURES_REQUIRED "muclient_viewer_cache;muclient_layout_not_an_arrangement")
    # The folder "missing" never exists.
    # The warning names the file only by its name, never the folder, which has the name of the user's account.
    # [0005-CA-08]
    muclient_add_run_test(muclient_viewer_goes_on_when_it_cannot_keep_the_arrangement
        "--authoring;--cache;${viewer_cache};--frames;30;--user-folder;${layout_dir}/missing" 0
        "client: drew 30 frames, as --frames asked;authoring: the arrangement of the tools was not kept: could not write the file authoring-layout\\.ini\\.new: "
        ABSENT "[error];the tools open in the;${layout_dir}")
    set_tests_properties(muclient_viewer_goes_on_when_it_cannot_keep_the_arrangement PROPERTIES
        FIXTURES_REQUIRED muclient_viewer_cache)

    # CA-11 of slice 5: a model that cannot be opened leaves the window open, without a model, and the log says which
    # and why (the decision of the owner in slice 5, T19); only its capture ends with 1, so the proof fails.
    set(viewer_broken_patterns
        "viewer: loading the model test/broken, with its textures looked for in textures/test"
        "viewer: could not open the model test/broken: the model models/test/broken\\.nxmodel is not valid: "
        "client: drew 30 frames, as --frames asked"
        "${first_frame_order}")
    # [0005-CA-11]
    muclient_add_run_test(muclient_viewer_stays_open_for_a_model_that_cannot_be_opened
        "--authoring;--cache;${viewer_cache};--model;test/broken;--frames;30" 0
        "${viewer_broken_patterns}"
        OWN_USER_FOLDER
        ABSENT "[error];the first frame of the model")
    # [0005-CA-11]
    muclient_add_run_test(muclient_capture_ends_for_a_model_that_cannot_be_opened
        "--capture;${CMAKE_CURRENT_BINARY_DIR}/capture_viewer_test/broken.png;--authoring;--cache;${viewer_cache};--model;test/broken"
        1 "client: could not capture the model test/broken: the model models/test/broken\\.nxmodel is not valid: ")
    set_tests_properties(muclient_viewer_stays_open_for_a_model_that_cannot_be_opened
        muclient_capture_ends_for_a_model_that_cannot_be_opened PROPERTIES FIXTURES_REQUIRED muclient_viewer_cache)

    # CA-18: with --authoring, the capture draws without a window the proof scene of the viewer, its puppet, or a
    # model of the cache, as the viewer starts showing it, at tick 10 with alpha 0.5. The comparison of the proof
    # scene with the approved image is in tests/visual. The cache is opened, and the model found, before the GPU
    # starts.
    set(capture_viewer_dir "${CMAKE_CURRENT_BINARY_DIR}/capture_viewer_test")
    file(MAKE_DIRECTORY "${capture_viewer_dir}")
    set(capture_proof_patterns
        "viewer: loaded the model proof/puppet in [0-9]+ ms: 3 of 3 meshes drawn, 3 textures, 1 clips"
        "viewer: the capture of the model proof/puppet drew 3 meshes with 26 triangles, at tick 10 with alpha 0\\.5"
        "client: wrote the proof scene of the model viewer to .*viewer-proof\\.png")
    muclient_add_run_test(muclient_captures_the_proof_scene_of_the_viewer
        "--capture;${capture_viewer_dir}/viewer-proof.png;--authoring" 0 "${capture_proof_patterns}"
        ABSENT "[error];checkerboard")
    set(capture_model_patterns
        "viewer: loaded the model test/model in [0-9]+ ms: 3 of 4 meshes drawn, 1 textures, 1 clips"
        "viewer: the capture of the model test/model drew 3 meshes with 4 triangles, at tick 10 with alpha 0\\.5"
        "client: wrote the model test/model to .*model\\.png")
    muclient_add_run_test(muclient_captures_a_model_of_the_cache
        "--capture;${capture_viewer_dir}/model.png;--authoring;--cache;${viewer_cache};--model;test/model" 0
        "${capture_model_patterns}"
        ABSENT "[error]")
    muclient_add_run_test(muclient_capture_ends_without_the_gpu_for_a_model_not_in_the_cache
        "--capture;${capture_viewer_dir}/missing.png;--authoring;--cache;${viewer_cache};--model;test/missing" 1
        "client: the model test/missing is not in the cache .*cache: the file models/test/missing\\.nxmodel does not exist"
        ABSENT "video driver")
    set_tests_properties(muclient_captures_a_model_of_the_cache
        muclient_capture_ends_without_the_gpu_for_a_model_not_in_the_cache PROPERTIES
        FIXTURES_REQUIRED muclient_viewer_cache)
    # With --tools, the capture draws the proof scene of the viewer with the tools of the viewer over it, without a
    # cache, and the visual proof of tests/visual compares it with the approved image. Since slice 6, the tools
    # have the panels Characters and Monsters, with the data file of the characters, which the capture reads before
    # the video starts, as the window does: from the folder data next to MuClient, so the test runs from another
    # folder.
    set(capture_tools_patterns
        "viewer: read the data of the characters from characters\\.json: 16 actions of the player, 7 classes, 17 monster models and 20 monsters.*platform: video driver"
        "viewer: the list of models is empty: no cache is open"
        "viewer: the capture of the model proof/puppet drew 3 meshes with 26 triangles, at tick 10 with alpha 0\\.5, and the tools over it drew [0-9]+ commands"
        "client: wrote the proof scene of the model viewer with its tools to .*viewer-tools\\.png")
    # [0005-CA-15] [0006-CA-13]
    muclient_add_run_test(muclient_captures_the_proof_scene_with_the_tools
        "--capture;${capture_viewer_dir}/viewer-tools.png;--authoring;--tools" 0 "${capture_tools_patterns}"
        ABSENT "[error];[warning];checkerboard")
    set_tests_properties(muclient_captures_the_proof_scene_with_the_tools PROPERTIES
        WORKING_DIRECTORY "${viewer_test_dir}")
    muclient_add_run_test(muclient_tools_come_with_a_capture "--authoring;--cache;${viewer_cache};--tools" 2
        "--tools draws the tools over the proof scene of the viewer in a capture, so it comes with --capture;Usage: MuClient")
    muclient_add_run_test(muclient_capture_with_the_tools_comes_without_a_model
        "--capture;${capture_viewer_dir}/tools-model.png;--authoring;--tools;--cache;${viewer_cache};--model;test/model" 2
        "--tools draws the proof scene of the viewer, a model of its own, so it comes without --cache;Usage: MuClient")
    # With --parts, the capture draws the puppet of the proof scene in parts, without a cache: the skeleton without
    # meshes and then the three parts, opened as the body of a monster, with their textures in the folder of the
    # data. The visual proof of tests/visual compares it with the approved image of slice 4.
    set(capture_parts_patterns
        "viewer: loaded the monster Proof Puppet in Parts in [0-9]+ ms: 3 of 3 meshes of its 3 parts drawn, 3 textures, 1 clips of the model proof/puppet_bones"
        "viewer: the capture of the monster Proof Puppet in Parts drew 3 meshes with 26 triangles, at tick 10 with alpha 0\\.5"
        "client: wrote the proof scene of the model viewer in parts to .*viewer-parts\\.png")
    # [0006-CA-07]
    muclient_add_run_test(muclient_captures_the_proof_scene_in_parts
        "--capture;${capture_viewer_dir}/viewer-parts.png;--authoring;--parts" 0 "${capture_parts_patterns}"
        ABSENT "[error];checkerboard")
    muclient_add_run_test(muclient_parts_come_with_a_capture "--authoring;--cache;${viewer_cache};--parts" 2
        "--parts draws the proof scene of the viewer in parts in a capture, so it comes with --capture;Usage: MuClient")
    muclient_add_run_test(muclient_capture_in_parts_comes_without_the_tools
        "--capture;${capture_viewer_dir}/parts-tools.png;--authoring;--parts;--tools" 2
        "--parts draws the proof scene of the viewer in parts, a model of its own without the tools, so it comes without --tools;Usage: MuClient")
    # The folder "missing" never exists.
    muclient_add_run_test(muclient_reports_a_capture_of_the_viewer_it_cannot_write
        "--capture;${capture_viewer_dir}/missing/viewer-proof.png;--authoring" 1
        "client: could not capture the proof scene of the model viewer: could not write the PNG file .*viewer-proof\\.png")

    muclient_add_run_test(muclient_viewer_needs_the_cache "--authoring;--model;test/model" 2
        "--authoring needs --cache, the folder of the converted cache;Usage: MuClient")
    muclient_add_run_test(muclient_capture_comes_without_a_user_folder
        "--capture;${capture_viewer_dir}/user.png;--authoring;--user-folder;user" 2
        "--capture draws one scene without a window, which keeps no arrangement, so it comes without --user-folder;Usage: MuClient")
    # The window opens without a model (CA-13 of slice 5), but the capture draws the model it was given.
    muclient_add_run_test(muclient_capture_of_the_cache_needs_a_model
        "--capture;${capture_viewer_dir}/no-model.png;--authoring;--cache;${viewer_cache}" 2
        "--capture draws one model of the cache, so it needs --model, the name of the model in the cache;Usage: MuClient")
    muclient_add_run_test(muclient_viewer_refuses_a_name_outside_the_cache
        "--authoring;--cache;${viewer_cache};--model;../model" 2
        "--model needs the name of a model in the cache: the model models/\\.\\./model\\.nxmodel has the part \\.\\. at its byte 7;Usage: MuClient")
    # With --record, the way to the world comes too, and the viewer names --connect, the first of them.
    set(server_options_connect "--connect;127.0.0.1:1;--account;tester")
    set(server_options_replay "--replay;session.mucap")
    set(server_options_record "${server_options_connect};--record;session.mucap")
    foreach(option IN ITEMS connect replay record)
        set(named "${option}")
        if(option STREQUAL "record")
            set(named "connect")
        endif()
        muclient_add_run_test(muclient_viewer_comes_without_${option}
            "--authoring;--cache;${viewer_cache};--model;test/model;${server_options_${option}}" 2
            "--authoring opens the model viewer without a server, so it comes without --${named};Usage: MuClient"
            ABSENT "Password of the account")
    endforeach()
else()
    # The one of --walk is out of the loop, because the tag of a criterion needs the name of its test written.
    # [0009-CA-16]
    muclient_add_run_test(muclient_player_build_refuses_walk "--walk;test/model" 2
        "--walk exists only in the development build;Usage: MuClient")
    foreach(option IN ITEMS authoring map at ground cache model textures user-folder tools parts)
        muclient_add_run_test(muclient_player_build_refuses_${option} "--${option};test/model" 2
            "--${option} exists only in the development build;Usage: MuClient")
    endforeach()
endif()

# CA-15 of slice 8: the map tool, only in the development build, first without a session. A cache of the test, written by
# muonline_map_test_cache (Tests/MapCacheWriterTest.cpp), has the map of world1, with 48 x 40 cells, and others; the
# first map of the list opens by itself. The log names the map by its grid in the cache, and never the folder of the
# cache nor the one of --user-folder. The refusals of the player build are with those of the viewer, above.
if(NEXUM_AUTHORING)
    set(map_test_dir "${CMAKE_CURRENT_BINARY_DIR}/map_test")
    set(map_cache "${map_test_dir}/cache")
    file(MAKE_DIRECTORY "${map_cache}/attributes/world1" "${map_cache}/attributes/world10"
        "${map_cache}/attributes/world31" "${map_cache}/attributes/world40")
    add_test(NAME muclient_map_test_cache_is_written COMMAND muonline_map_test_cache "${map_cache}")
    set_tests_properties(muclient_map_test_cache_is_written PROPERTIES FIXTURES_SETUP muclient_map_cache)

    set(map_grid "attributes/world1/terrain1\\.nxcells")
    set(map_patterns
        "authoring: ${nexum_authoring_shell_mark}"
        "map: read the data of the characters from characters\\.json: 16 actions of the player, 7 classes, 17 monster models and 20 monsters"
        "\\[warning\\] ground: the ground of world1 is not drawn: could not read the ground grid ground/world1\\.nxtiles"
        "map: the map tool opened without a session.*map: the list of maps has 5 maps, read from cache\\.nxindex.*map: the map ${map_grid} is open, with 48 x 40 cells.*map: the first frame of the map ${map_grid} drew the tools with [1-9][0-9]* commands.*client: drew 150 frames, as --frames asked.*authoring: the arrangement of the tools was kept in map-layout\\.ini"
        "${first_frame_order}")
    # [0008-CA-15] [0009-CA-05]
    muclient_add_run_test(muclient_map_tool_opens_a_map
        "--authoring;--map;--cache;${map_cache};--frames;150" 0
        "${map_patterns};${run_summary_start}150 frames, ${run_summary_times}"
        OWN_USER_FOLDER
        ABSENT "[error];[warning] map;[warning] authoring;viewer:;${map_test_dir};${muclient_user_folders}"
        ONCE "${run_summary_start}")
    set_tests_properties(muclient_map_tool_opens_a_map PROPERTIES FIXTURES_REQUIRED muclient_map_cache)

    # The program that ends with its first frame, while a worker may still read the index or the map.
    muclient_add_run_test(muclient_map_tool_ends_while_a_worker_may_read
        "--authoring;--map;--cache;${map_cache};--frames;1" 0
        "client: drew 1 frames, as --frames asked"
        OWN_USER_FOLDER
        ABSENT "[error];[warning] map")
    set_tests_properties(muclient_map_tool_ends_while_a_worker_may_read PROPERTIES
        FIXTURES_REQUIRED muclient_map_cache)

    # A cache without maps, such as the one of the tests of the viewer, which has models and textures as an import of
    # before slice 8 left them, one without an index and one whose index is not valid leave the window open, with the
    # reason in the log and in the panel (Tests/MapToolsTest.cpp). Only a folder that does not exist ends the program,
    # before the window.
    set(map_problem_dir "${map_test_dir}/problems")
    file(MAKE_DIRECTORY "${map_problem_dir}/no-index" "${map_problem_dir}/bad-index")
    file(WRITE "${map_problem_dir}/bad-index/cache.nxindex" "This is not an index of a cache.\n")
    set(map_problem_arguments "--frames;60")
    set(map_problem_start "\\[warning\\] map: the list of maps is empty: ")
    set(map_problem_end "client: drew 60 frames, as --frames asked")
    muclient_add_run_test(muclient_map_tool_stays_open_for_a_cache_without_maps
        "--authoring;--map;--cache;${viewer_cache};${map_problem_arguments}" 0
        "${map_problem_start}cache\\.nxindex has no attribute grid of a map;${map_problem_end}"
        OWN_USER_FOLDER
        ABSENT "[error];is open, with")
    set_tests_properties(muclient_map_tool_stays_open_for_a_cache_without_maps PROPERTIES
        FIXTURES_REQUIRED muclient_viewer_cache)
    muclient_add_run_test(muclient_map_tool_stays_open_for_a_cache_without_an_index
        "--authoring;--map;--cache;${map_problem_dir}/no-index;${map_problem_arguments}" 0
        "${map_problem_start}could not read cache\\.nxindex: the file cache\\.nxindex does not exist;${map_problem_end}"
        OWN_USER_FOLDER
        ABSENT "[error];is open, with")
    muclient_add_run_test(muclient_map_tool_stays_open_for_an_index_that_is_not_valid
        "--authoring;--map;--cache;${map_problem_dir}/bad-index;${map_problem_arguments}" 0
        "${map_problem_start}cache\\.nxindex is not valid: the data does not start with the mark NXCACHE;${map_problem_end}"
        OWN_USER_FOLDER
        ABSENT "[error];is open, with")
    muclient_add_run_test(muclient_map_tool_ends_without_a_window_for_a_cache_that_does_not_exist
        "--authoring;--map;--cache;${map_problem_dir}/missing" 1
        "client: could not open the cache .*missing: it does not exist"
        ABSENT "video driver")

    # The map tool keeps its arrangement in map-layout.ini, beside the file of the viewer in the same folder, which it
    # neither reads nor changes: here that file is not even an arrangement, and nothing warns about it. That each tool
    # leaves the file of the other as it was, both ways, is in Tests/MapToolsTest.cpp (CA-11 of slice 8).
    set(map_layout "${map_test_dir}/layout")
    file(MAKE_DIRECTORY "${map_layout}")
    file(WRITE "${map_test_dir}/file-of-the-viewer.ini" "This is not an arrangement.\n")
    add_test(NAME muclient_map_layout_folder_starts_without_its_file
        COMMAND "${CMAKE_COMMAND}" -E rm -f "${map_layout}/map-layout.ini")
    add_test(NAME muclient_map_layout_folder_gets_the_file_of_the_viewer
        COMMAND "${CMAKE_COMMAND}" -E copy
            "${map_test_dir}/file-of-the-viewer.ini" "${map_layout}/authoring-layout.ini")
    set_tests_properties(muclient_map_layout_folder_starts_without_its_file
        muclient_map_layout_folder_gets_the_file_of_the_viewer PROPERTIES FIXTURES_SETUP muclient_map_layout_folder)
    muclient_add_run_test(muclient_map_tool_writes_its_own_arrangement
        "--authoring;--map;--cache;${map_cache};--frames;30;--user-folder;${map_layout}" 0
        "authoring: the arrangement of the tools was kept in map-layout\\.ini"
        ABSENT "[error];[warning] authoring;the tools open in the;authoring-layout")
    set_tests_properties(muclient_map_tool_writes_its_own_arrangement PROPERTIES
        FIXTURES_REQUIRED "muclient_map_cache;muclient_map_layout_folder"
        FIXTURES_SETUP muclient_map_layout_kept)
    muclient_add_run_test(muclient_map_tool_reads_its_own_arrangement
        "--authoring;--map;--cache;${map_cache};--frames;30;--user-folder;${map_layout}" 0
        "authoring: the tools open in the arrangement of map-layout\\.ini"
        ABSENT "[error];[warning] authoring;authoring-layout")
    set_tests_properties(muclient_map_tool_reads_its_own_arrangement PROPERTIES
        FIXTURES_REQUIRED "muclient_map_cache;muclient_map_layout_kept")
    add_test(NAME muclient_map_tool_leaves_the_file_of_the_viewer
        COMMAND "${CMAKE_COMMAND}" -E compare_files
            "${map_test_dir}/file-of-the-viewer.ini" "${map_layout}/authoring-layout.ini")
    set_tests_properties(muclient_map_tool_leaves_the_file_of_the_viewer PROPERTIES
        FIXTURES_REQUIRED muclient_map_layout_kept)

    # A command line that the map tool cannot use ends with 2, before any question of a password; every refusal, with
    # its reason, is in Tests/ClientOptionsTest.cpp.
    muclient_add_run_test(muclient_map_tool_needs_the_cache "--authoring;--map" 2
        "--map needs --cache, the folder of the converted cache;Usage: MuClient")
    muclient_add_run_test(muclient_map_tool_comes_without_a_model
        "--authoring;--map;--cache;${map_cache};--model;test/model" 2
        "--map opens the map tool in place of the model viewer, so it comes without --model;Usage: MuClient")
    muclient_add_run_test(muclient_map_tool_replays_without_a_server
        "--authoring;--map;--cache;${map_cache};--replay;session.mucap;--connect;127.0.0.1:1;--account;tester" 2
        "--replay plays a recording without a server, so it comes without --connect;Usage: MuClient"
        ABSENT "Password of the account")
    # [0009-CA-16]
    muclient_add_run_test(muclient_map_tool_walks_only_with_a_live_session
        "--authoring;--map;--cache;${map_cache};--walk;135,125" 2
        "--walk needs --connect, the server where the character walks;Usage: MuClient")

    # For CA-17 of slice 8, whose proof is the comparison of tests/visual and the tests of muonline_tests: the capture of
    # the map tool draws, without a window, its proof scene, a map, a session and names of its own. It reads no file: it runs from a folder with an arrangement
    # that is not valid, and reads neither that one nor the one of the user folder, and the names of the monsters do not
    # come from the data file of the characters.
    set(map_capture_dir "${map_test_dir}/capture")
    file(MAKE_DIRECTORY "${map_capture_dir}")
    file(WRITE "${map_capture_dir}/map-layout.ini" "This is not an arrangement.\n")
    set(map_capture_patterns
        "render: GPU backend (vulkan|direct3d12|metal) on .*map: the list of maps has 4 maps, read from cache\\.nxindex"
        "map: the map ${map_grid} is open, with 45 x 41 cells.*map: the capture of the proof scene drew the tools with [1-9][0-9]* commands.*client: wrote the proof scene of the map tool to .*map-proof\\.png")
    muclient_add_run_test(muclient_captures_the_proof_scene_of_the_map_tool
        "--capture;${map_capture_dir}/map-proof.png;--authoring;--map" 0 "${map_capture_patterns}"
        ABSENT "[error];[warning];characters.json;arrangement;viewer:;opened the window")
    set_tests_properties(muclient_captures_the_proof_scene_of_the_map_tool PROPERTIES
        WORKING_DIRECTORY "${map_capture_dir}")
    # The folder "missing" never exists.
    muclient_add_run_test(muclient_reports_a_capture_of_the_map_tool_it_cannot_write
        "--capture;${map_capture_dir}/missing/map-proof.png;--authoring;--map" 1
        "client: could not capture the proof scene of the map tool: could not write the PNG file .*map-proof\\.png")
    muclient_add_run_test(muclient_capture_of_the_map_tool_comes_without_a_cache
        "--capture;${map_capture_dir}/cache.png;--authoring;--map;--cache;${map_cache}" 2
        "--capture with --map draws the proof scene of the map tool, with a map of its own, so it comes without --cache;Usage: MuClient")

    # For CA-20 of slice 10, whose proof is in muonline_tests (Tests/GroundCaptureTest.cpp): the capture of the ground of
    # the first map of a cache opens the cache before the video, and ends with the reason when the ground cannot be
    # drawn. The maps of the cache of the tests have none.
    muclient_add_run_test(muclient_reports_a_ground_it_cannot_capture
        "--capture;${map_capture_dir}/ground.png;--authoring;--map;--ground;--cache;${map_cache};--at;12,9" 1
        "client: could not capture the ground of the first map of the cache: the ground of the first map cannot be drawn: could not read the ground grid ground/world1\\.nxtiles")
    set_tests_properties(muclient_reports_a_ground_it_cannot_capture PROPERTIES FIXTURES_REQUIRED muclient_map_cache)
    muclient_add_run_test(muclient_captures_no_ground_of_a_cache_that_does_not_exist
        "--capture;${map_capture_dir}/ground.png;--authoring;--map;--ground;--cache;${map_problem_dir}/missing" 1
        "client: could not open the cache .*missing: it does not exist"
        ABSENT "video driver")
endif()

# CA-04, CA-05 and CA-08 of slice 2: the recording and the replay, only in the development build. A session that
# never reaches the world, against the closed port of the tests above, is recorded with its header and its end,
# and then replayed. The recordings of the fuzz target (Tests/FuzzSeeds/Recording) are replayed at their pace: one
# to its end, and one whose second tick differs; and so is the reference recording (CA-07). The client refuses a
# file it cannot write before the password, and a file that is not a recording before the window opens.
if(NEXUM_AUTHORING)
    set(record_test_dir "${CMAKE_CURRENT_BINARY_DIR}/record_test")
    file(MAKE_DIRECTORY "${record_test_dir}")
    file(WRITE "${record_test_dir}/not-a-recording.txt" "This is not a recording.\n")
    set(recordings "${CMAKE_CURRENT_SOURCE_DIR}/../Tests/FuzzSeeds/Recording")

    set(record_patterns
        "client: the session ends: never in the world, pings sent: 0"
        "client: wrote the recording to .*closed\\.mucap: 0 messages, 0 commands, 0 ticks and 0 checkpoints")
    muclient_add_run_test(muclient_records_a_session_that_never_reaches_the_world
        "${online_arguments};--record;${record_test_dir}/closed.mucap;--server-version;OpenMU test" 1
        "${record_patterns}"
        INPUT "${online_test_dir}/longest-password.txt"
        ABSENT "${longest_password}")
    set_tests_properties(muclient_records_a_session_that_never_reaches_the_world PROPERTIES
        FIXTURES_SETUP muclient_closed_recording)
    set(closed_replay_patterns
        "replay: replaying 0 messages, 0 commands, 0 ticks and 0 checkpoints, recorded by the Nexum ${version_pattern} with the server OpenMU test"
        "replay: the replay reached the end of the recording, where the session failed"
        "client: the session ends: never in the world, the replay checked 0 messages, 0 commands, 0 ticks and 0 checkpoints")
    muclient_add_run_test(muclient_replays_a_session_that_never_reached_the_world
        "--replay;${record_test_dir}/closed.mucap" 0 "${closed_replay_patterns}")
    set_tests_properties(muclient_replays_a_session_that_never_reached_the_world PROPERTIES
        FIXTURES_REQUIRED muclient_closed_recording)

    set(whole_replay_patterns
        "replay: the replay is in the world, with the hero 0200"
        "replay: the replay reached the end of the recording, where the client ended it: every tick and checkpoint"
        "client: the session ends: [0-9]+ s in the world, the replay checked 3 messages, 0 commands, 2 ticks and 1 checkpoint")
    muclient_add_run_test(muclient_replays_a_recording_to_its_end "--replay;${recordings}/two-ticks.bin" 0
        "${whole_replay_patterns}")
    # The same messages, with two walks of the player, the second one in a tick of its own. The recording has no answer
    # to them, and the pace of the frames decides how many cells the character walks before its end.
    set(walks_replay_patterns
        "replay: replaying 3 messages, 2 commands, 3 ticks and 1 checkpoint, recorded by"
        "replay: the replay reached the end of the recording, where the client ended it: every tick and checkpoint"
        "client: the session ends: [0-9]+ s in the world, the replay checked 3 messages, 2 commands, 3 ticks and 1 checkpoint"
        "client: the walk of the hero: cells walked: [1-9][0-9]*, requests sent: 2, confirmed: 0, shortened: 0, corrected: 0, unanswered: 0, still waiting: 2, corrections of the position: 0")
    # [0009-CA-13] [0009-CA-16]
    muclient_add_run_test(muclient_replays_the_walks_of_a_recording "--replay;${recordings}/two-ticks-with-walks.bin" 0
        "${walks_replay_patterns}"
        ABSENT "[error]"
        ONCE "client: the walk of the hero: ")
    set(difference_patterns
        "replay: the tick 2 at 340000 us took [0-9]+ events in the recording, but [0-9]+ in the replay"
        "client: the session ends: [0-9]+ s in the world, the replay checked 3 messages, 0 commands, 1 tick and 0 checkpoints")
    # [0009-CA-05]
    muclient_add_run_test(muclient_reports_the_difference_of_a_replay
        "--replay;${recordings}/tick-difference.bin" 1 "${difference_patterns};${run_summary}"
        ONCE "${run_summary_start}")

    # CA-07: the reference recording of the local OpenMU 0.10.1 (Tests/Recordings), at its recorded pace of about 20
    # seconds: test0Dk walks, test1Dk appears in view and leaves it, and every tick and checkpoint matches. How many
    # cells the character walks before the end depends on the pace of the frames, and the requests do not.
    set(reference_patterns
        "replay: replaying 32 messages, 8 commands, 21 ticks and 4 checkpoints, recorded by the Nexum 0\\.0\\.0 with the server OpenMU 0\\.10\\.1"
        "world: the player test0Dk \\(0x0200, the hero\\) walks from \\(135, 125\\) to \\(140, 124\\)"
        "world: the player test1Dk \\(0x033B\\) appeared at \\(137, 134\\)"
        "world: the player test1Dk \\(0x033B\\) left the view"
        "replay: the replay reached the end of the recording, where the client ended it: every tick and checkpoint matched"
        "client: the session ends: [0-9]+ s in the world, the replay checked 32 messages, 8 commands, 21 ticks and 4 checkpoints, objects in view: 6"
        "client: the walk of the hero: cells walked: [1-9][0-9]*, requests sent: 8, confirmed: 8, shortened: 0, corrected: 0, unanswered: 0, still waiting: 0, corrections of the position: 0")
    set(reference_recording "${CMAKE_CURRENT_SOURCE_DIR}/../Tests/Recordings/openmu-two-players.mucap")
    # [0009-CA-05] [0009-CA-13]
    muclient_add_run_test(muclient_replays_the_reference_recording "--replay;${reference_recording}" 0
        "${reference_patterns};${run_summary}"
        ABSENT "[error]"
        ONCE "${run_summary_start}")

    # A replay that the client ends before the end of its recording checked only a part of it, and ends with an
    # error: here --frames ends it after 2 frames of the about 20 seconds of the reference recording. If the first frame
    # is slow, the second one already has the first command of the recording, which left 0.15 s after its start.
    set(stopped_replay_patterns
        "client: drew 2 frames, as --frames asked"
        "client: the replay stopped before the end of the recording, so it checked only a part of it"
        "client: the session ends: .*the replay checked [0-9]+ messages?, (0 commands|1 command), [0-9]+ ticks? and 0 checkpoints")
    muclient_add_run_test(muclient_fails_a_replay_stopped_before_its_end "--replay;${reference_recording};--frames;2"
        1 "${stopped_replay_patterns}"
        ABSENT "every tick and checkpoint matched")

    # CA-15 of slice 8: the same recordings, and the same session, in the map tool, with the lines and the exit codes of
    # above. --frames, with more frames than any run draws, makes the end of the session end the program, which
    # otherwise stays open until somebody closes it (Tests/MapSessionTest.cpp).
    set(map_session_arguments "--authoring;--map;--cache;${map_cache};--frames;4294967295")
    set(map_reference_patterns
        "map: the map tool opened with a session.*${reference_patterns}"
        "map: the map ${map_grid} is open, with 48 x 40 cells.*map: the first frame of the map ${map_grid} drew the tools with [1-9][0-9]* commands.*replay: the replay reached the end of the recording.*client: the server ended the session.*authoring: the arrangement of the tools was kept in map-layout\\.ini"
        "${first_frame_order}")
    # [0008-CA-15] [0009-CA-05]
    muclient_add_run_test(muclient_map_tool_replays_the_reference_recording
        "${map_session_arguments};--replay;${reference_recording}" 0 "${map_reference_patterns};${run_summary}"
        OWN_USER_FOLDER
        ABSENT "[error];[warning] map;[warning] authoring;client: drew;stays open;${map_test_dir};${muclient_user_folders}"
        ONCE "${run_summary_start}")
    # [0009-CA-05]
    muclient_add_run_test(muclient_map_tool_reports_the_difference_of_a_replay
        "${map_session_arguments};--replay;${recordings}/tick-difference.bin" 1 "${difference_patterns};${run_summary}"
        OWN_USER_FOLDER
        ABSENT "stays open"
        ONCE "${run_summary_start}")
    muclient_add_run_test(muclient_map_tool_fails_a_replay_stopped_before_its_end
        "--authoring;--map;--cache;${map_cache};--frames;2;--replay;${reference_recording}"
        1 "${stopped_replay_patterns}"
        OWN_USER_FOLDER
        ABSENT "every tick and checkpoint matched")
    # The password is typed in the terminal, as without the tool, after the cache and the file of the recording, and
    # never reaches the output.
    set(map_record_patterns
        "Password of the account tester: "
        "session: connecting to the Connect Server at 127\\.0\\.0\\.1:1"
        "client: the session ends: never in the world, pings sent: 0"
        "client: wrote the recording to .*map-closed\\.mucap: 0 messages, 0 commands, 0 ticks and 0 checkpoints")
    muclient_add_run_test(muclient_map_tool_records_a_session_that_never_reaches_the_world
        "${map_session_arguments};${online_arguments};--record;${record_test_dir}/map-closed.mucap" 1
        "${map_record_patterns}"
        OWN_USER_FOLDER
        INPUT "${online_test_dir}/longest-password.txt"
        ABSENT "${longest_password}")
    # The cells of --walk reach the tool. Without the character in the world, nobody walks, and the end of the session
    # has nothing to say about a walk. The walk itself is in Tests/WalkRoundTest.cpp and Tests/MapSessionTest.cpp.
    # [0009-CA-16]
    muclient_add_run_test(muclient_map_tool_takes_the_cells_of_walk
        "${map_session_arguments};${online_arguments};--walk;135,125;--walk;140,130" 1
        "map: the character goes around 2 points, as --walk asked;client: the session ends: never in the world"
        OWN_USER_FOLDER
        INPUT "${online_test_dir}/longest-password.txt"
        ABSENT "${longest_password};the walk of the hero")
    muclient_add_run_test(muclient_map_tool_refuses_an_input_without_a_password
        "${map_session_arguments};${online_arguments}" 1
        "MuClient: could not read the password: the input ended before a line was typed"
        OWN_USER_FOLDER
        INPUT "${online_test_dir}/no-password.txt"
        ABSENT "video driver")
    set_tests_properties(muclient_map_tool_replays_the_reference_recording
        muclient_map_tool_reports_the_difference_of_a_replay muclient_map_tool_fails_a_replay_stopped_before_its_end
        muclient_map_tool_records_a_session_that_never_reaches_the_world muclient_map_tool_takes_the_cells_of_walk
        muclient_map_tool_refuses_an_input_without_a_password PROPERTIES FIXTURES_REQUIRED muclient_map_cache)
    # A cache that cannot be opened ends the program before the question of the password, and leaves the file of
    # --record, here one of before, as it was.
    file(WRITE "${record_test_dir}/kept.mucap" "This is a recording of before.\n")
    file(WRITE "${record_test_dir}/kept-as-it-was.txt" "This is a recording of before.\n")
    muclient_add_run_test(muclient_map_tool_opens_the_cache_before_the_session
        "--authoring;--map;--cache;${map_problem_dir}/missing;${online_arguments};--record;${record_test_dir}/kept.mucap" 1
        "client: could not open the cache .*missing: it does not exist"
        INPUT "${online_test_dir}/longest-password.txt"
        ABSENT "Password of the account;wrote the recording;video driver")
    set_tests_properties(muclient_map_tool_opens_the_cache_before_the_session PROPERTIES
        FIXTURES_SETUP muclient_map_kept_recording)
    add_test(NAME muclient_map_tool_leaves_the_file_of_a_recording_it_did_not_start
        COMMAND "${CMAKE_COMMAND}" -E compare_files
            "${record_test_dir}/kept-as-it-was.txt" "${record_test_dir}/kept.mucap")
    set_tests_properties(muclient_map_tool_leaves_the_file_of_a_recording_it_did_not_start PROPERTIES
        FIXTURES_REQUIRED muclient_map_kept_recording)

    muclient_add_run_test(muclient_refuses_a_recording_it_cannot_write
        "${online_arguments};--record;${record_test_dir}/missing/session.mucap" 1
        "client: could not write the recording: could not write the file .*missing.session\\.mucap: "
        INPUT "${online_test_dir}/longest-password.txt"
        ABSENT "Password of the account;Connect Server")
    set(not_a_recording_patterns
        "client: could not read the recording .*not-a-recording\\.txt: the recording does not start with the mark")
    muclient_add_run_test(muclient_refuses_a_file_that_is_not_a_recording
        "--replay;${record_test_dir}/not-a-recording.txt" 1 "${not_a_recording_patterns}"
        ABSENT "video driver")
    # A recording of the slice 2, whose reason says what to do.
    set(previous_recording_patterns
        "client: could not read the recording .*previous-format-version\\.bin: the recording is of the format version 1, .*: this Nexum reads only the version 2, so record the session again")
    # [0009-CA-13]
    muclient_add_run_test(muclient_refuses_a_recording_of_the_previous_version
        "--replay;${recordings}/previous-format-version.bin" 1 "${previous_recording_patterns}"
        ABSENT "video driver")
else()
    foreach(option IN ITEMS record server-version replay)
        muclient_add_run_test(muclient_player_build_refuses_${option} "--${option};session.mucap" 2
            "--${option} exists only in the development build;Usage: MuClient")
    endforeach()
endif()
