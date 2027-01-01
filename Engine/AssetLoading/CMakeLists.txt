# What opens the files of the cache and takes them to the GPU (docs/adr/0059-carga-num-modulo-proprio.md): a folder of
# the disk as a source of the VFS, and the loading of a model in two phases, the reading on a worker (Engine/Jobs) and
# the sending to the GPU (Engine/Render) within a budget of time of the frame (Engine/Time). The formats and the VFS
# stay in Engine/Assets, below this module, so a program that only reads a format brings none of these. Inside, it
# depends on Engine/Platform, which lists a folder and reads a file. It knows nothing of any game (INV-03).
nexum_add_library(nexum_asset_loading
    ALIAS Nexum::AssetLoading
    SOURCES
        Private/FolderSource.cpp
        Private/ModelLoader.cpp
    PUBLIC_DEPS Nexum::Assets Nexum::Core Nexum::Jobs Nexum::Render Nexum::Time
    PRIVATE_DEPS Nexum::Platform)

add_subdirectory(Tests)
