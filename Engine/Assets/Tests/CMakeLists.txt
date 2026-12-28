nexum_add_tests(nexum_assets_tests
    SOURCES
        CacheIndexTest.cpp
        CellFieldTest.cpp
        HeaderStartTest.cpp
        HeightFieldTest.cpp
        ModelTest.cpp
        TextureTest.cpp
        VfsTest.cpp
    DEPS Nexum::Assets nexum_test_paths)

# CA-08 of slice 4: the loading of a model, read on the workers and sent to the real graphics card, as the tests of
# Engine/Render do: a hardware one on the developer's computer and a software one on the CI machines. A test program
# of its own, so the other tests of the formats need neither a GPU nor workers.
nexum_add_tests(nexum_assets_loading_tests
    SOURCES ModelLoaderTest.cpp
    DEPS Nexum::Assets Nexum::Platform)
# It limits the time of a frame while a worker reads, so it runs alone (P-0060): a computer busy with the other test
# programs could make a frame late.
set_tests_properties(nexum_assets_loading_tests PROPERTIES RUN_SERIAL TRUE)

# CA-08, CA-10 and CA-11 of slice 3, CA-03 of slice 7 and CA-05 of slice 8: the reading never asks memory for more
# data than the bytes that are left can hold. It is a test program of its own, because the allocation counter
# replaces the global allocation functions of C++ for the whole program that links it
# (tests/architecture/frame_allocations).
nexum_add_tests(nexum_assets_allocation_tests
    SOURCES
        CacheIndexAllocationTest.cpp
        CellFieldAllocationTest.cpp
        HeightFieldAllocationTest.cpp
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
nexum_add_fuzz_target(nexum_assets_height_field
    SOURCES HeightFieldFuzzTest.cpp
    SEEDS "${CMAKE_CURRENT_SOURCE_DIR}/FuzzSeeds/HeightField"
    DEPS Nexum::Assets)
nexum_add_fuzz_target(nexum_assets_cell_field
    SOURCES CellFieldFuzzTest.cpp
    SEEDS "${CMAKE_CURRENT_SOURCE_DIR}/FuzzSeeds/CellField"
    DEPS Nexum::Assets)
