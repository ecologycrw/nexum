# The only module that talks to the GPU, through SDL GPU (INV-10, docs/adr/0029-sdl3-e-sdl-gpu.md).
# SDL stays private: the other modules see only the Public folder.
nexum_add_library(nexum_render
    ALIAS Nexum::Render
    SOURCES
        Private/BufferUpload.cpp
        Private/DrawList.cpp
        Private/DrawRecording.cpp
        Private/FrameStats.cpp
        Private/GpuBackend.cpp
        Private/GpuDevice.cpp
        Private/GpuPipeline.cpp
        Private/GroundPass.cpp
        Private/GroundStore.cpp
        Private/MeshStore.cpp
        Private/OffscreenTarget.cpp
        Private/OverlayList.cpp
        Private/OverlayPass.cpp
        Private/PipelineCache.cpp
        Private/SceneList.cpp
        Private/ScenePass.cpp
        Private/ShaderCode.cpp
        Private/TestCard.cpp
        Private/TextureStack.cpp
        Private/TextureStore.cpp
        Private/TextureUpload.cpp
        Private/WindowTarget.cpp
    PUBLIC_DEPS Nexum::Core Nexum::Debug Nexum::Platform
    PRIVATE_DEPS SDL3::SDL3)

# The statistics of each frame (Nexum/Render/FrameStats.hpp) are counted only in the development build. The
# definition is public, so the tests and the game see the same value as the module.
target_compile_definitions(nexum_render PUBLIC NEXUM_FRAME_STATS_ENABLED=$<BOOL:${NEXUM_AUTHORING}>)

# The shaders, compiled by the developer and embedded by Private/ShaderCode.cpp (ADR 0048).
include("${CMAKE_CURRENT_SOURCE_DIR}/Shaders.cmake")

add_subdirectory(Tests)
