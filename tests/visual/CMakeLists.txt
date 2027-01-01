# The visual proof of the slices (docs/VISUAL.md). The approved images live in approved/, a "trava": only an image
# the owner approved goes there. MuClient --capture and visualproof exist only in the development build.
#
# visual_proof_add_scene(name approved_file tolerance [CAPTURE file] [PIXELS_BEYOND count] [ARGUMENTS arguments...])
# captures the proof scene with MuClient --capture and the arguments, and compares it with the approved image: no
# channel of a pixel farther than the tolerance, but in at most PIXELS_BEYOND pixels (0 without it). The capture
# stays in the build folder, for the AI and the reviewer to open, named CAPTURE, or as the approved image without
# it: a scene compared with the approved image of another one needs a name of its own, so neither capture takes the
# place of the other. The label runs every scene: py scripts/dev.py one --label visual-proof.
function(visual_proof_add_scene name approved tolerance)
    cmake_parse_arguments(PARSE_ARGV 3 scene "" "CAPTURE;PIXELS_BEYOND" "ARGUMENTS")
    if(NOT DEFINED scene_CAPTURE)
        set(scene_CAPTURE "${approved}")
    endif()
    if(NOT DEFINED scene_PIXELS_BEYOND)
        set(scene_PIXELS_BEYOND 0)
    endif()
    # Joined with $<SEMICOLON>, so the list reaches the script as a single argument.
    list(JOIN scene_ARGUMENTS "$<SEMICOLON>" joined_arguments)
    add_test(NAME ${name}
        COMMAND ${CMAKE_TEST_LAUNCHER} "${CMAKE_COMMAND}"
            -DCLIENT=$<TARGET_FILE:MuClient>
            "-DCLIENT_ARGUMENTS=${joined_arguments}"
            -DVISUALPROOF=$<TARGET_FILE:visualproof>
            "-DCAPTURE=${CMAKE_CURRENT_BINARY_DIR}/${scene_CAPTURE}"
            "-DAPPROVED=${CMAKE_CURRENT_SOURCE_DIR}/approved/${approved}"
            -DTOLERANCE=${tolerance}
            -DPIXELS_BEYOND=${scene_PIXELS_BEYOND}
            -P "${CMAKE_CURRENT_SOURCE_DIR}/CheckProofScene.cmake")
    set_tests_properties(${name} PROPERTIES LABELS visual-proof)
endfunction()

if(NEXUM_AUTHORING)
    # CA-07 of specs/0000-fundacao/spec.md: the test card at tick 50 with alpha 0.5, at most 1 level per channel
    # and no pixel beyond.
    visual_proof_add_scene(visual_proof_0000_test_card 0000-test-card.png 1)
    # The two scenes of the puppet allow at most 5 pixels beyond 1 level, for llvmpipe, the GPU drawn by software on
    # the Linux of the CI (TD-0056, P-0008). The owner chose 30 for the scene of slice 4 on 2026-12-11, and 5 for both
    # on 2026-12-15; if either scene fails again for that reason, both go back to 30.
    # CA-18 of specs/0004-visualizador/spec.md: the puppet of the model viewer at tick 10 with alpha 0.5, with the
    # camera the viewer starts with. llvmpipe gave 5 pixels another texel where two texels meet.
    visual_proof_add_scene(visual_proof_0004_model_viewer 0004-model-viewer.png 1 PIXELS_BEYOND 5
        ARGUMENTS --authoring)
    # [0005-CA-15] [0006-CA-13]
    # CA-15 of specs/0005-imgui/spec.md: the same puppet with the tools of the viewer over it, in 1024 x 768, in the
    # default arrangement and framed in the center that the panels leave free (the decision of the owner in T24).
    # llvmpipe gave 1 pixel at the edge of the glow of the hand another color. CA-13 of
    # specs/0006-classes-e-monstros/spec.md: since slice 6, in 1280 x 768 (the decision of the owner in T27), with
    # the panels Characters and Monsters in tabs beside Models and Animations under them, so this scene takes the
    # place of the one of slice 5, with the image the owner approved.
    visual_proof_add_scene(visual_proof_0006_authoring_shell 0006-authoring-shell.png 1 PIXELS_BEYOND 5
        ARGUMENTS --authoring --tools)
    # [0006-CA-07]
    # CA-07 of specs/0006-classes-e-monstros/spec.md: the puppet of slice 4 in parts, a skeleton without meshes and
    # the parts over its pose, opened as the body of a monster of the look level 0, draws the pixels of the approved
    # image of slice 4, with its tolerance; no new image.
    visual_proof_add_scene(visual_proof_0006_puppet_parts 0004-model-viewer.png 1 CAPTURE 0006-puppet-parts.png
        PIXELS_BEYOND 5 ARGUMENTS --authoring --parts)
    # [0009-CA-18]
    # CA-17 of specs/0008-mapa-em-2d/spec.md, whose tag is in muonline_tests: the map tool in 1280 x 768, in its
    # default arrangement, over a map and a session of its own, without a cache, a server and a pointer: a region of
    # each attribute, the "F", the three kinds of mark and the five panels. Each cell has 16 whole pixels, so its edges
    # never cut one. CA-18 of specs/0009-andar/spec.md: since slice 9, the character and a monster walk, each in the
    # middle of a step, with the way of the character and the cross on its target, so this scene takes the place of the
    # one of slice 8, with the image the owner approved.
    visual_proof_add_scene(visual_proof_0009_map_tool 0009-map-tool.png 1 ARGUMENTS --authoring --map)

    # T26 of specs/0010-chao-em-3d/tasks.md, only until the owner approves the two images of that slice: the build
    # draws the scenes of proposed/ and writes how many pixels of each one differ from there, on each system of the CI,
    # where the output of a test that passes is not shown. It approves nothing, and no test uses it. The tests
    # visual_proof_0010_ground and visual_proof_0010_map_tool take its place, with the tolerance that the owner approves
    # with the images. The profiler build of the CI has no screen, and the sanitizer build would measure the same.
    nexum_add_program(visual_proof_measures
        SOURCES ProofMeasures.cpp
        DEPS MuOnline Nexum::Debug Nexum::Platform Nexum::Render)
    if(NOT NEXUM_SANITIZE AND NOT NEXUM_PROFILER)
        set(proof_measures visual_proof_measures "${CMAKE_CURRENT_BINARY_DIR}/proposed"
            "${CMAKE_CURRENT_SOURCE_DIR}/proposed")
        set(other_backend "")
        if(WIN32)
            set(other_backend COMMAND visual_proof_measures "${CMAKE_CURRENT_BINARY_DIR}/proposed-direct3d12"
                "${CMAKE_CURRENT_SOURCE_DIR}/proposed" direct3d12)
        endif()
        add_custom_target(visual_proof_proposed ALL COMMAND ${proof_measures} ${other_backend} VERBATIM
            COMMENT "Measuring the proposed images of the visual proof")
    endif()
endif()
