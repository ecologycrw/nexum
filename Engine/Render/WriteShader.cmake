# Compiles one shader of the engine to one format of SDL GPU and writes its bytes as a text .inc file, which
# Private/ShaderCode.cpp embeds (docs/adr/0048-shaders-compilados-no-windows.md). The target nexum_render_shaders
# (Shaders.cmake) and the test nexum_render_shaders_match (Tests/CheckShaders.cmake) run it in script mode, once for
# each shader and format:
#
#   cmake -D SHADERCROSS=program -D SOURCE=Name.stage.hlsl -D FORMAT=SPIRV|DXIL|MSL -D WORK_FOLDER=folder
#         -D OUTPUT=Name.stage.ending.inc -P WriteShader.cmake
#
# The stage is in the name of the shader: vert for the vertex shader and frag for the fragment shader.
#
# The .inc is written in WORK_FOLDER and then moved over OUTPUT in a single step, so a run that stops midway leaves
# the old file or the new one whole, never half of one. WORK_FOLDER and OUTPUT must be on the same disk, as the
# build folders of the presets are.

# A script run with -P is outside the project, so it states the version of CMake of the repository itself. Without
# it, CMake 3 reads the script with its oldest rules, in which a quoted variable in if() can be read twice.
cmake_minimum_required(VERSION 3.28)

foreach(name IN ITEMS SHADERCROSS SOURCE FORMAT WORK_FOLDER OUTPUT)
    if(NOT DEFINED ${name} OR "${${name}}" STREQUAL "")
        message(FATAL_ERROR "WriteShader.cmake needs -D ${name}=...")
    endif()
endforeach()

if(SOURCE MATCHES "\\.vert\\.hlsl$")
    set(stage vertex)
elseif(SOURCE MATCHES "\\.frag\\.hlsl$")
    set(stage fragment)
else()
    message(FATAL_ERROR "The shader ${SOURCE} does not end with .vert.hlsl or .frag.hlsl")
endif()

if(NOT EXISTS "${SHADERCROSS}")
    message(FATAL_ERROR
        "The shader compiler is missing: ${SHADERCROSS}. Configuring the player build takes the shader tools out "
        "of vcpkg_installed; configure a development preset of Windows again (windows-dev), which brings them "
        "back from the vcpkg cache.")
endif()

get_filename_component(source_name "${SOURCE}" NAME)
get_filename_component(include_folder "${SOURCE}" DIRECTORY)
get_filename_component(text_name "${OUTPUT}" NAME)
string(REGEX REPLACE "\\.inc$" "" compiled_name "${text_name}")
set(compiled "${WORK_FOLDER}/${compiled_name}")
set(text "${WORK_FOLDER}/${text_name}")
file(MAKE_DIRECTORY "${WORK_FOLDER}")
file(REMOVE "${compiled}" "${text}")

execute_process(
    COMMAND "${SHADERCROSS}" "${SOURCE}" --source HLSL --dest "${FORMAT}" --stage "${stage}" --entrypoint main
            --include "${include_folder}" --output "${compiled}"
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE output)
if(NOT result EQUAL 0 OR NOT EXISTS "${compiled}")
    message(FATAL_ERROR "shadercross could not compile ${source_name} to ${FORMAT} (${result}):\n${output}")
endif()

file(READ "${compiled}" hexadecimal HEX)
if(hexadecimal STREQUAL "")
    message(FATAL_ERROR "shadercross wrote an empty ${FORMAT} file for ${source_name}")
endif()

# Each byte in decimal, followed by a comma. Each pair of hexadecimal digits is marked with a ";" first and then
# replaced by its value; a replaced byte ends with a ",", so a pair is only ever found at its own place.
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "\\1;" bytes "${hexadecimal}")
set(digits 0 1 2 3 4 5 6 7 8 9 a b c d e f)
foreach(high RANGE 15)
    list(GET digits ${high} high_digit)
    foreach(low RANGE 15)
        list(GET digits ${low} low_digit)
        math(EXPR value "${high} * 16 + ${low}")
        string(REPLACE "${high_digit}${low_digit};" "${value}," bytes "${bytes}")
    endforeach()
endforeach()
# 16 bytes on each line.
string(REPEAT "[0-9]+," 16 line)
string(REGEX REPLACE "(${line})" "\\1\n" bytes "${bytes}")
if(NOT bytes MATCHES "\n$")
    string(APPEND bytes "\n")
endif()

# The lines end with LF on every system, as Git keeps them (.gitattributes): file(WRITE) would write CRLF on
# Windows, and the file in the repository would never match the one written again. The content has no @, so
# CONFIGURE copies it unchanged.
file(CONFIGURE OUTPUT "${text}"
    CONTENT
        "// ${FORMAT} of ${source_name}, written by the target nexum_render_shaders. Do not edit: change the shader\n// and run the target (docs/adr/0048-shaders-compilados-no-windows.md).\n${bytes}"
    @ONLY
    NEWLINE_STYLE UNIX)
file(RENAME "${text}" "${OUTPUT}")
