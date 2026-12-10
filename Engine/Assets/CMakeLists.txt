# The formats of the cache that the engine writes and reads: the model, the texture and the index
# (docs/adr/0044-formatos-do-cache-e-bibliotecas-do-importador.md), and the VFS that finds the files of the game. The
# module depends on the core and, inside, on Engine/Platform, which lists a folder and reads a file; it knows nothing
# of any game (INV-03).
nexum_add_library(nexum_assets
    ALIAS Nexum::Assets
    SOURCES
        Private/CacheIndexReading.cpp
        Private/CacheIndexRules.cpp
        Private/CacheIndexWriting.cpp
        Private/FolderSource.cpp
        Private/ModelReading.cpp
        Private/ModelRules.cpp
        Private/ModelWriting.cpp
        Private/Text.cpp
        Private/TextureReading.cpp
        Private/TextureRules.cpp
        Private/TextureWriting.cpp
        Private/Vfs.cpp
    PUBLIC_DEPS Nexum::Core
    PRIVATE_DEPS Nexum::Platform)

add_subdirectory(Tests)
