# The formats of the cache that the engine writes and reads: the model, the texture and the index
# (docs/adr/0044-formatos-do-cache-e-bibliotecas-do-importador.md), the height grid (the plan of slice 7) and the
# cell grid (the plan of slice 8); the VFS that finds the files of the game, and the loading of a model in two
# phases: the reading on a worker (Engine/Jobs) and the sending to the GPU (Engine/Render) within a budget of time
# of the frame (Engine/Time). Inside, it depends on Engine/Platform, which lists a folder and reads a file. It knows
# nothing of any game (INV-03).
nexum_add_library(nexum_assets
    ALIAS Nexum::Assets
    SOURCES
        Private/CacheIndexReading.cpp
        Private/CacheIndexRules.cpp
        Private/CacheIndexWriting.cpp
        Private/CellField.cpp
        Private/FolderSource.cpp
        Private/HeaderStart.cpp
        Private/HeightField.cpp
        Private/ModelLoader.cpp
        Private/ModelReading.cpp
        Private/ModelRules.cpp
        Private/ModelWriting.cpp
        Private/Text.cpp
        Private/TextureReading.cpp
        Private/TextureRules.cpp
        Private/TextureWriting.cpp
        Private/Vfs.cpp
    PUBLIC_DEPS Nexum::Core Nexum::Jobs Nexum::Render Nexum::Time
    PRIVATE_DEPS Nexum::Platform)

add_subdirectory(Tests)
