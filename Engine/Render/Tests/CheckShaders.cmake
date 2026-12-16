# [0004-CA-05]
# [0005-CA-06]
# Compiles every shader of Engine/Render again, in the build folder, and checks that each .inc file in the repository
# is the same, byte for byte, as the one written now (docs/adr/0048-shaders-compilados-no-windows.md). A shader changed
# without running the target nexum_render_shaders, or a .inc edited by hand, fails here. It also checks that the
# folder has exactly the shaders of NEXUM_SHADERS and their .inc files, so no shader or .inc escapes the comparison.
#
#   cmake -D SHADERCROSS=program -D WRITER=WriteShader.cmake -D SHADER_FOLDER=folder -D SHADERS=list
#         -D FORMATS=list -D ENDINGS=list -D COMPARED=list -D TEST_FOLDER=folder -P CheckShaders.cmake
#
# SHADERS, FORMATS and ENDINGS are the lists of Engine/Render/Shaders.cmake; COMPARED is the part of FORMATS that this
# system compiles and compares. The .inc files are written with the same script as the target (WriteShader.cmake).

# A script run with -P is outside the project, so it states the version of CMake of the repository itself. Without
# it, CMake 3 reads the script with its oldest rules, in which if() does not know IN_LIST.
cmake_minimum_required(VERSION 3.28)

foreach(name IN ITEMS SHADERCROSS WRITER SHADER_FOLDER SHADERS FORMATS ENDINGS COMPARED TEST_FOLDER)
    if(NOT DEFINED ${name} OR "${${name}}" STREQUAL "")
        message(FATAL_ERROR "CheckShaders.cmake needs -D ${name}=...")
    endif()
endforeach()

set(update_hint
    "After changing a shader, run the target nexum_render_shaders in the development build of Windows and "
    "commit the .inc files with the change (Engine/Render/Shaders.cmake).")
string(JOIN "" update_hint ${update_hint})

# The files the folder must have, and the ones it has.
set(expected_shaders "")
set(expected_texts "")
foreach(shader IN LISTS SHADERS)
    list(APPEND expected_shaders "${shader}.hlsl")
    foreach(ending IN LISTS ENDINGS)
        list(APPEND expected_texts "${shader}.${ending}.inc")
    endforeach()
endforeach()
file(GLOB found_shaders RELATIVE "${SHADER_FOLDER}" "${SHADER_FOLDER}/*.hlsl")
file(GLOB found_texts RELATIVE "${SHADER_FOLDER}" "${SHADER_FOLDER}/*.inc")

set(problems "")
foreach(found IN LISTS found_shaders)
    if(NOT found IN_LIST expected_shaders)
        list(APPEND problems "${found} is not in NEXUM_SHADERS (Engine/Render/Shaders.cmake), so it is never compiled")
    endif()
endforeach()
foreach(expected IN LISTS expected_shaders)
    if(NOT expected IN_LIST found_shaders)
        list(APPEND problems "${expected} is in NEXUM_SHADERS, but the file does not exist")
    endif()
endforeach()
foreach(found IN LISTS found_texts)
    if(NOT found IN_LIST expected_texts)
        list(APPEND problems "${found} belongs to no shader and format of Engine/Render/Shaders.cmake")
    endif()
endforeach()
foreach(expected IN LISTS expected_texts)
    if(NOT expected IN_LIST found_texts)
        list(APPEND problems "${expected} is missing")
    endif()
endforeach()
if(problems)
    list(JOIN problems "\n  " problems)
    message(FATAL_ERROR "the folder ${SHADER_FOLDER} does not match the list of shaders:\n  ${problems}\n${update_hint}")
endif()

# Every shader written again, in each format compared on this system.
set(work_folder "${TEST_FOLDER}/work")
set(written_folder "${TEST_FOLDER}/written")
file(REMOVE_RECURSE "${TEST_FOLDER}")
file(MAKE_DIRECTORY "${written_folder}")

set(compared_texts "")
foreach(shader IN LISTS SHADERS)
    foreach(format ending IN ZIP_LISTS FORMATS ENDINGS)
        if(NOT format IN_LIST COMPARED)
            continue()
        endif()
        set(text "${shader}.${ending}.inc")
        execute_process(
            COMMAND "${CMAKE_COMMAND}"
                -D "SHADERCROSS=${SHADERCROSS}"
                -D "SOURCE=${SHADER_FOLDER}/${shader}.hlsl"
                -D "FORMAT=${format}"
                -D "WORK_FOLDER=${work_folder}"
                -D "OUTPUT=${written_folder}/${text}"
                -P "${WRITER}"
            RESULT_VARIABLE result
            OUTPUT_VARIABLE output
            ERROR_VARIABLE output
            TIMEOUT 120)
        if(NOT result EQUAL 0)
            message(FATAL_ERROR "${shader}.hlsl could not be compiled to ${format} again (${result}):\n${output}")
        endif()
        list(APPEND compared_texts "${text}")
    endforeach()
endforeach()

# The line where two texts stop being the same, counted from 1, in `variable`. The .inc files have no ";", so each
# line is one item of the list. When one text is shorter, its missing lines are empty and differ from the other's.
function(first_different_line variable recorded written)
    string(REPLACE "\n" ";" recorded_lines "${recorded}")
    string(REPLACE "\n" ";" written_lines "${written}")
    set(line 1)
    foreach(recorded_line written_line IN ZIP_LISTS recorded_lines written_lines)
        if(NOT "${recorded_line}" STREQUAL "${written_line}")
            break()
        endif()
        math(EXPR line "${line} + 1")
    endforeach()
    set(${variable} ${line} PARENT_SCOPE)
endfunction()

set(different "")
foreach(text IN LISTS compared_texts)
    file(READ "${SHADER_FOLDER}/${text}" recorded)
    file(READ "${written_folder}/${text}" written)
    if(NOT recorded STREQUAL written)
        first_different_line(line "${recorded}" "${written}")
        list(APPEND different "${text}, from line ${line}")
    endif()
endforeach()
if(different)
    list(JOIN different "\n  " different)
    message(FATAL_ERROR
        "these .inc files differ from what shadercross writes from their shaders now "
        "(the new ones are in ${written_folder}):\n  ${different}\n${update_hint}")
endif()

list(LENGTH compared_texts compared_count)
list(JOIN COMPARED ", " compared_formats)
message(STATUS "${compared_count} .inc files are the same as their shaders compiled again (${compared_formats})")
