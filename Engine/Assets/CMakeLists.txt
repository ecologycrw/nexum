# The formats of the cache that the engine writes and reads: the model, the texture and the index
# (docs/adr/0044-formatos-do-cache-e-bibliotecas-do-importador.md), the height grid (the plan of slice 7), the cell
# grid (the plan of slice 8) and the tile grid (docs/adr/0058-grade-do-chao-e-versao-3-da-conversao.md); and the VFS
# that finds the files of the game in the sources that it is given. It links only the core: it never opens a file,
# starts a thread or talks to the GPU, so a program that only reads a format brings neither SDL nor the workers. What
# does all that is Engine/AssetLoading, above it (docs/adr/0059-carga-num-modulo-proprio.md). It knows nothing of any
# game (INV-03).
nexum_add_library(nexum_assets
    ALIAS Nexum::Assets
    SOURCES
        Private/CacheIndexReading.cpp
        Private/CacheIndexRules.cpp
        Private/CacheIndexWriting.cpp
        Private/CellField.cpp
        Private/GridHeader.cpp
        Private/HeaderStart.cpp
        Private/HeightField.cpp
        Private/ModelReading.cpp
        Private/ModelRules.cpp
        Private/ModelWriting.cpp
        Private/Text.cpp
        Private/TextureReading.cpp
        Private/TextureRules.cpp
        Private/TextureWriting.cpp
        Private/TileField.cpp
        Private/Vfs.cpp
    PUBLIC_DEPS Nexum::Core)

add_subdirectory(Tests)
