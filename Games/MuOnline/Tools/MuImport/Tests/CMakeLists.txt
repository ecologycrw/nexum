# CA-05 to CA-07, CA-09 and CA-10 of slice 3: the map cipher, the opening of the model files and the reading of their
# body, with the vectors of the knowledge center; the conversion: the model of the engine, the marks of the materials
# and the names in the cache; the pose of one key, with the normals; the textures, with the mark MUX and the
# enlargement; and their conversion to the texture of the engine. The JPEG files of the tests are written by
# JpegWriter.hpp, without the decoder, which only Private/Formats/Texture/ may use.
nexum_add_tests(muimport_tests
    SOURCES
        JpegTextureTest.cpp
        KeyPoseTest.cpp
        MapCipherTest.cpp
        MaterialTagReadingTest.cpp
        ModelConversionTest.cpp
        ModelFileTest.cpp
        NameEscapingTest.cpp
        SourceModelTest.cpp
        TextureConversionTest.cpp
        TgaTextureTest.cpp
    DEPS muimport_formats muimport_output muimport_tool)

# CA-05 and CA-09 of slice 3: the reading of the body reserves nothing for a count before checking it, and the reading
# of a texture nothing for its image before finding its pixels or checking its size. It is a test program of its own,
# because the allocation counter replaces the global allocation functions of C++ for the whole program that links it
# (tests/architecture/frame_allocations).
nexum_add_tests(muimport_allocation_tests
    SOURCES
        JpegTextureAllocationTest.cpp
        SourceModelAllocationTest.cpp
        TgaTextureAllocationTest.cpp
    DEPS muimport_formats nexum_test_allocation_counter)

# CA-14 of slice 3: a fuzz target for each reader of an original file. The one of the models also converts each
# model it reads, writes it in the format of the engine and reads it back, and the two of the textures do the same
# with each texture (TextureFuzzChecks.hpp). Their seeds, all of them content of the Nexum's own, run here as a test
# on every system.
nexum_add_fuzz_target(muimport_model
    SOURCES ModelFuzzTest.cpp
    SEEDS "${CMAKE_CURRENT_SOURCE_DIR}/FuzzSeeds/Model"
    DEPS muimport_formats muimport_output muimport_tool)

nexum_add_fuzz_target(muimport_ozj
    SOURCES JpegTextureFuzzTest.cpp
    SEEDS "${CMAKE_CURRENT_SOURCE_DIR}/FuzzSeeds/JpegTexture"
    DEPS muimport_formats muimport_tool)

nexum_add_fuzz_target(muimport_ozt
    SOURCES TgaTextureFuzzTest.cpp
    SEEDS "${CMAKE_CURRENT_SOURCE_DIR}/FuzzSeeds/TgaTexture"
    DEPS muimport_formats muimport_tool)
