nexum_add_tests(nexum_assets_tests
    SOURCES
        CacheIndexTest.cpp
        ModelTest.cpp
        TextureTest.cpp
        VfsTest.cpp
    DEPS Nexum::Assets nexum_test_paths)

# CA-08, CA-10 and CA-11 of slice 3: the reading never asks memory for more data than the bytes that are left can
# hold. It is a test program of its own, because the allocation counter replaces the global allocation functions of
# C++ for the whole program that links it (tests/architecture/frame_allocations).
nexum_add_tests(nexum_assets_allocation_tests
    SOURCES
        CacheIndexAllocationTest.cpp
        ModelAllocationTest.cpp
        TextureAllocationTest.cpp
    DEPS Nexum::Assets nexum_test_allocation_counter)

# A fuzz target for each reader of outside data: its seeds run here as a test on every system.
nexum_add_fuzz_target(nexum_assets_model
    SOURCES ModelFuzzTest.cpp
    SEEDS "${CMAKE_CURRENT_SOURCE_DIR}/FuzzSeeds/Model"
    DEPS Nexum::Assets)
nexum_add_fuzz_target(nexum_assets_texture
    SOURCES TextureFuzzTest.cpp
    SEEDS "${CMAKE_CURRENT_SOURCE_DIR}/FuzzSeeds/Texture"
    DEPS Nexum::Assets)
nexum_add_fuzz_target(nexum_assets_cache_index
    SOURCES CacheIndexFuzzTest.cpp
    SEEDS "${CMAKE_CURRENT_SOURCE_DIR}/FuzzSeeds/CacheIndex"
    DEPS Nexum::Assets)
