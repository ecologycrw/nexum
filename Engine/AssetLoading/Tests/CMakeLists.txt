# CA-08 of slice 4: the loading of a model, read on the workers and sent to the real graphics card, as the tests of
# Engine/Render do: a hardware one on the developer's computer and a software one on the CI machines. CA-06 of slice
# 4: a folder of the disk as a source of the VFS. CA-09 of slice 10: a model of a folder, from the disk to the GPU.
nexum_add_tests(nexum_asset_loading_tests
    SOURCES
        FolderSourceTest.cpp
        ModelLoaderTest.cpp
    DEPS Nexum::AssetLoading Nexum::Platform nexum_test_paths)
# It limits the time of a frame while a worker reads, so it runs alone (P-0060): a computer busy with the other test
# programs could make a frame late.
set_tests_properties(nexum_asset_loading_tests PROPERTIES RUN_SERIAL TRUE)
