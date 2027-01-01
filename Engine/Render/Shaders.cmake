# The shaders of the engine are written in HLSL, in Private/Shaders, and compiled by the developer to the three
# formats of SDL GPU: SPIR-V (Vulkan), DXIL (Direct3D 12) and MSL (Metal). The results stay in the repository, as
# the .inc files beside each shader, and every build only embeds them, with no shader tool
# (docs/adr/0048-shaders-compilados-no-windows.md).
#
# After changing a shader, run the target nexum_render_shaders in the development build of Windows, the only one
# with the shader tools of vcpkg (the license terms of Microsoft in the DXC package allow its use solely on Windows),
# and commit the .inc files with the change:
#
#   py scripts/dev.py one nexum_render_shaders
#
# The player build never has the target, and in the development builds of Linux and macOS it only says where it
# runs. The test
# nexum_render_shaders_match (Tests/CheckShaders.cmake) compiles the shaders again in the build folder and fails
# while a .inc differs from its shader.

set(NEXUM_SHADER_FOLDER "${CMAKE_CURRENT_LIST_DIR}/Private/Shaders")
set(NEXUM_SHADER_WRITER "${CMAKE_CURRENT_LIST_DIR}/WriteShader.cmake")
# Each shader is the file <name>.hlsl, with the stage in its name: vert or frag. The ground shaders draw the ground of
# the scene, the model shaders draw its meshes, and the overlay shaders draw the 2D list over it.
set(NEXUM_SHADERS Ground.vert Ground.frag Model.vert Model.frag Overlay.vert Overlay.frag)
# The formats of SDL GPU, and the ending of the .inc file of each one, in the same order.
set(NEXUM_SHADER_FORMATS SPIRV DXIL MSL)
set(NEXUM_SHADER_ENDINGS spv dxil msl)
set(NEXUM_SHADERCROSS
    "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/tools/sdl3-shadercross/shadercross${CMAKE_EXECUTABLE_SUFFIX}")

# nexum_shader_commands(VARIABLE var WORK_FOLDER folder OUTPUT_FOLDER folder)
# The commands that compile every shader to every format and write the .inc files in OUTPUT_FOLDER, ready for
# add_custom_target or add_custom_command.
function(nexum_shader_commands)
    cmake_parse_arguments(PARSE_ARGV 0 ARG "" "VARIABLE;WORK_FOLDER;OUTPUT_FOLDER" "")
    set(commands "")
    foreach(shader IN LISTS NEXUM_SHADERS)
        foreach(format ending IN ZIP_LISTS NEXUM_SHADER_FORMATS NEXUM_SHADER_ENDINGS)
            list(APPEND commands COMMAND "${CMAKE_COMMAND}"
                -D "SHADERCROSS=${NEXUM_SHADERCROSS}"
                -D "SOURCE=${NEXUM_SHADER_FOLDER}/${shader}.hlsl"
                -D "FORMAT=${format}"
                -D "WORK_FOLDER=${ARG_WORK_FOLDER}"
                -D "OUTPUT=${ARG_OUTPUT_FOLDER}/${shader}.${ending}.inc"
                -P "${NEXUM_SHADER_WRITER}")
        endforeach()
    endforeach()
    set(${ARG_VARIABLE} "${commands}" PARENT_SCOPE)
endfunction()

if(NOT NEXUM_AUTHORING)
    # The player build only embeds the shaders.
elseif(WIN32 AND "shader-tools" IN_LIST VCPKG_MANIFEST_FEATURES)
    if(NOT EXISTS "${NEXUM_SHADERCROSS}")
        message(WARNING
            "The shader compiler is missing (${NEXUM_SHADERCROSS}), so the target nexum_render_shaders will fail. "
            "Configure a development preset of Windows again (windows-dev), which brings it back.")
    endif()
    nexum_shader_commands(VARIABLE commands
        WORK_FOLDER "${CMAKE_CURRENT_BINARY_DIR}/shaders/written"
        OUTPUT_FOLDER "${NEXUM_SHADER_FOLDER}")
    add_custom_target(nexum_render_shaders
        ${commands}
        COMMENT "Compiling the shaders of Engine/Render and writing their .inc files"
        VERBATIM)
else()
    add_custom_target(nexum_render_shaders
        COMMAND "${CMAKE_COMMAND}" -E echo
            "The shaders are compiled only in the development build of Windows (ADR 0048)."
        COMMAND "${CMAKE_COMMAND}" -E false
        VERBATIM)
endif()
