# CA-05 to CA-07 and CA-09 to CA-12 of slice 3: the map cipher, the opening of the model files and the reading of
# their body, with the vectors of the knowledge center; the conversion: the model of the engine, the marks of the
# materials and the names in the cache; the pose of one key, with the normals; the textures, with the mark MUX and the
# enlargement; their conversion to the texture of the engine; the conversion of a whole file, with its outcome; and
# the command line, the listing of the installation and its fingerprint, the names in the cache, the folder of the
# cache, the check and the import, in installations of the tests written in the build folder (InstallationFolder.hpp);
# and the counts of the models, the report and the exit codes of the commands.
# The JPEG files of the tests are written by JpegWriter.hpp, without the decoder, which only Private/Formats/Texture/
# may use.
nexum_add_tests(muimport_tests
    SOURCES
        CacheFolderTest.cpp
        CacheNamesTest.cpp
        CommandsTest.cpp
        FileConversionTest.cpp
        ImportReportTest.cpp
        InstallationCheckTest.cpp
        InstallationFingerprintTest.cpp
        InstallationImportTest.cpp
        InstallationTest.cpp
        JpegTextureTest.cpp
        KeyPoseTest.cpp
        MapCipherTest.cpp
        MaterialTagReadingTest.cpp
        ModelConversionTest.cpp
        ModelCountsTest.cpp
        ModelFileTest.cpp
        NameEscapingTest.cpp
        OptionsTest.cpp
        SourceModelTest.cpp
        TextureConversionTest.cpp
        TgaTextureTest.cpp
    DEPS muimport_formats muimport_output muimport_tool Nexum::Platform nexum_test_paths)

# CA-11 and CA-12 of slice 3: the listing of the installation does not follow a symbolic link, and the cache never
# writes or removes through one in the place of a result or of the report. It is a test program of its own, because on Windows an account may not
# have the privilege to create a symbolic link: then the test says so, and CTest reports this program as skipped, and
# not as passed. The links to folders that any account of Windows can create, the junctions, are tested in
# muimport_tests.
nexum_add_tests(muimport_link_tests
    SOURCES
        CacheLinkTest.cpp
        InstallationLinkTest.cpp
    DEPS muimport_output muimport_tool Nexum::Platform nexum_test_paths)
set_tests_properties(muimport_link_tests PROPERTIES SKIP_REGULAR_EXPRESSION "skipped: ")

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
