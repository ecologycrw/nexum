cmake_minimum_required(VERSION 3.28)

# The authoring mode exists only in the development build, never in the player build (INV-19).
option(NEXUM_AUTHORING "Build the authoring mode (tools for developers), never shipped to players" ON)

# The Tracy profiler (Engine/Debug), for the development build only. It is off by default because, when it is on,
# every program opens a network port for the Tracy viewer. The options come before project(), because vcpkg
# installs Tracy during project() only when the "profiler" feature of vcpkg.json is asked for.
option(NEXUM_PROFILER "Build with the Tracy profiler (development build only)" OFF)
include("${CMAKE_CURRENT_SOURCE_DIR}/Engine/Debug/ProfilerOption.cmake")
nexum_check_profiler_option("${NEXUM_PROFILER}" "${NEXUM_AUTHORING}")
if(NEXUM_PROFILER)
    list(APPEND VCPKG_MANIFEST_FEATURES "profiler")
endif()

project(Nexum VERSION 0.0.0 LANGUAGES CXX)

# The project does not use C++20 modules (docs/adr/0003-linguagem-build-e-dependencias.md).
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(NexumSanitizers)
include(NexumModule)
include(NexumPacketGen)
include(NexumFuzzing)

find_package(SDL3 CONFIG REQUIRED)
find_package(asio CONFIG REQUIRED)
find_package(tl-expected CONFIG REQUIRED)
find_package(doctest CONFIG REQUIRED)
# The threads of the system, for the workers of Engine/Jobs.
find_package(Threads REQUIRED)
# The math of the engine: only the headers of GLM (glm::glm-header-only), behind the math header of the core
# (ADR 0033).
find_package(glm CONFIG REQUIRED)
# The libraries of the importer never enter the player build (INV-02, ADR 0044): libjpeg-turbo opens the JPEG of the
# textures, and cgltf, a single header with no target, checks the glTF in the tests of the importer.
if(NEXUM_AUTHORING)
    find_package(libjpeg-turbo CONFIG REQUIRED)
    find_path(CGLTF_INCLUDE_DIRS "cgltf.h" REQUIRED)
endif()

enable_testing()

add_subdirectory(Engine/Core)
add_subdirectory(Engine/Assets)
add_subdirectory(Engine/Animation)
add_subdirectory(Engine/Time)
add_subdirectory(Engine/Jobs)
add_subdirectory(Engine/Debug)
add_subdirectory(Engine/Net)
add_subdirectory(Engine/Platform)
add_subdirectory(Engine/Render)
add_subdirectory(Engine/AssetLoading)
# The mark of the shell of the authoring tools (CA-03 of slice 5): a text that only Engine/Authoring has. The shell
# writes it in the log when it starts, so it is in the bytes of every program that carries the shell. It is set outside
# the if(NEXUM_AUTHORING) block, because the test of the player build looks for it too, to prove that it is absent.
set(nexum_authoring_shell_mark "the shell of the authoring tools starts")
# The shell of the authoring tools and the owner of Dear ImGui exists only in the development build (INV-19,
# docs/adr/0049-imgui-no-engine-authoring.md).
if(NEXUM_AUTHORING)
    add_subdirectory(Engine/Authoring)
endif()
add_subdirectory(Kit/GridRpg)
add_subdirectory(Games/MuOnline)
# The tools never enter the player build (INV-02).
if(NEXUM_AUTHORING)
    add_subdirectory(Tools/PacketGen)
    add_subdirectory(Tools/VisualProof)
    add_subdirectory(Games/MuOnline/Tools/MuImport)
endif()
add_subdirectory(tests)
