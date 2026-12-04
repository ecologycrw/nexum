# The formats of the cache that the engine writes and reads: the model, the texture and the index
# (docs/adr/0044-formatos-do-cache-e-bibliotecas-do-importador.md). The module depends only on the core and knows
# nothing of any game (INV-03).
nexum_add_library(nexum_assets
    ALIAS Nexum::Assets
    SOURCES
        Private/CacheIndexReading.cpp
        Private/CacheIndexRules.cpp
        Private/CacheIndexWriting.cpp
        Private/ModelReading.cpp
        Private/ModelRules.cpp
        Private/ModelWriting.cpp
        Private/Text.cpp
        Private/TextureReading.cpp
        Private/TextureRules.cpp
        Private/TextureWriting.cpp
    PUBLIC_DEPS Nexum::Core)

add_subdirectory(Tests)
