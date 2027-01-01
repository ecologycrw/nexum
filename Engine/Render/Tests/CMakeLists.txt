# The device, texture, mesh, target, and scene, ground and overlay drawing tests use the real graphics card: a hardware
# one on the developer's computer and a software one on the CI machines (specs/0000-fundacao/plan.md). The draw list,
# scene list, overlay list, texture stack, frame statistics and test card tests need no GPU.
nexum_add_tests(nexum_render_tests
    SOURCES
        DrawListTest.cpp
        FrameStatsTest.cpp
        GpuDriverOrderTest.cpp
        GpuDeviceTest.cpp
        GroundDrawTest.cpp
        GroundMovementTest.cpp
        GroundPartsDrawTest.cpp
        GroundStoreTest.cpp
        MeshStoreTest.cpp
        OffscreenTargetTest.cpp
        OverlayDrawTest.cpp
        OverlayListTest.cpp
        SceneDrawTest.cpp
        SceneListTest.cpp
        TestCardTest.cpp
        TextureCopyTest.cpp
        TextureStackTest.cpp
        TextureStoreTest.cpp
        WindowTargetTest.cpp
    DEPS Nexum::Render Nexum::Time nexum_test_log nexum_test_paths)
# CA-14 of slice 4: the frames are counted only in the development build. The tests learn which build this is from
# the preset, apart from the definition of the module.
target_compile_definitions(nexum_render_tests PRIVATE NEXUM_RENDER_TESTS_AUTHORING=$<BOOL:${NEXUM_AUTHORING}>)

# CA-05 of slice 5: filling a full overlay list again for a new frame asks for no memory, and drawing it over a scene
# does not either, after the first frame with it, on the graphics card. The same for a scene with a ground, which
# serves CA-22 of slice 10. It is a test program of its own, because the
# allocation counter replaces the global allocation functions of C++ for the whole program that links it
# (tests/architecture/frame_allocations). CA-02 of slice 7: on Windows, it runs a second time, with Vulkan hidden,
# and checks that its device opened on Direct3D 12 (P-0051).
nexum_add_tests(nexum_render_allocation_tests
    SOURCES
        GroundAllocationTest.cpp
        OverlayListAllocationTest.cpp
    DEPS Nexum::Render nexum_test_allocation_counter nexum_test_gpu_backend)
include("${PROJECT_SOURCE_DIR}/tests/support/Direct3D12Run.cmake")
nexum_add_direct3d12_run(nexum_render_allocation_tests)

# CA-05 of slice 4 and CA-06 of slice 5 (the shaders of the overlay): each .inc file of Private/Shaders is the same,
# byte for byte, as what shadercross writes from its shader now (CheckShaders.cmake, ADR 0048). The script compiles every shader again in the build folder, with the
# writer of the target nexum_render_shaders (Shaders.cmake), and compares the three formats. The shader tools are
# only in the development builds of Windows, because the license terms of Microsoft in the DXC package allow its use
# solely on Windows (ADR 0048): in the development builds of Linux and macOS, the test says it was skipped and CTest
# counts it as skipped, never as passed. The player build has neither the tools nor the test.
if(NEXUM_AUTHORING AND WIN32 AND "shader-tools" IN_LIST VCPKG_MANIFEST_FEATURES)
    set(compared_formats SPIRV DXIL MSL)
    # Each list reaches the script as a single argument.
    list(JOIN NEXUM_SHADERS "$<SEMICOLON>" shaders)
    list(JOIN NEXUM_SHADER_FORMATS "$<SEMICOLON>" formats)
    list(JOIN NEXUM_SHADER_ENDINGS "$<SEMICOLON>" endings)
    list(JOIN compared_formats "$<SEMICOLON>" compared)
    add_test(NAME nexum_render_shaders_match
        COMMAND "${CMAKE_COMMAND}"
            "-DSHADERCROSS=${NEXUM_SHADERCROSS}"
            "-DWRITER=${NEXUM_SHADER_WRITER}"
            "-DSHADER_FOLDER=${NEXUM_SHADER_FOLDER}"
            "-DSHADERS=${shaders}"
            "-DFORMATS=${formats}"
            "-DENDINGS=${endings}"
            "-DCOMPARED=${compared}"
            "-DTEST_FOLDER=${CMAKE_CURRENT_BINARY_DIR}/shaders_match"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/CheckShaders.cmake")
elseif(NEXUM_AUTHORING)
    add_test(NAME nexum_render_shaders_match
        COMMAND "${CMAKE_COMMAND}" -E echo
            "skipped: this build has no shader tools, which only the development builds of Windows have")
    set_tests_properties(nexum_render_shaders_match PROPERTIES SKIP_REGULAR_EXPRESSION "skipped: ")
endif()
