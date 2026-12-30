# CA-05 to CA-07 and CA-09 to CA-12 of slice 3: the map cipher, the opening of the model files and the reading of
# their body, with the vectors of the knowledge center; the conversion: the model of the engine, the marks of the
# materials and the names in the cache, and the synthetic model placed by the pose of Engine/Animation; the normals
# that the glTF gets only approximately; the textures, with the mark MUX and the
# enlargement; their conversion to the texture of the engine; the conversion of a whole file, with its outcome; and
# the command line, the listing of the installation and its fingerprint, the names in the cache, the folder of the
# cache, the check and the import, in installations of the tests written in the build folder (InstallationFolder.hpp);
# and the counts of the models, the report and the exit codes of the commands. The folder of the cache is also read by
# the export (CA-13), whose glTF has its own program below.
# The JPEG files of the tests are written by JpegWriter.hpp, without the decoder, which only Private/Formats/Texture/
# may use. CA-05 of slice 7: the reading of the heights of the maps, with the two synthetic files of the knowledge
# center (KnowledgeCenterHeights.hpp), the mode of each folder, and each refusal and each warning. CA-06 of slice 7:
# the conversion of the heights to the height grid of the engine, read again, and their name in the cache; and the
# heights in the check and the import, with the second import, the import cut in the middle and the conversion
# version 2; and the part of the heights in the summaries and in the written report, and the exit code of a height
# that fails. CA-07 of slice 7: the BUX and the checksum of the data tables, with the vectors of the knowledge center;
# the profile of each table of fixed size, known by its path, in each language; and the check of a file of each
# profile, written by the test, with each difference as a warning; also of each profile with quantities, with the
# sizes of the plan and each quantity out of its limits; and the tables in the check and the import, each one checked
# in the index with its counts (TableFiles.hpp), a .bmd or a .cws without a profile, the files that are not opened and
# the exit code of a table different from its profile. CA-08 of slice 7: the part of the tables in the summaries and in
# the written report, with each table by profile and language, the whole check of its bytes, also of a kept one, the
# profiles and languages without a file (MissingTables.hpp) and the files without a profile. CA-09 of slice 7: the
# identification of an audio file by its content, with WAV, MP3 and Ogg files written by the test (AudioFiles.hpp):
# each kind, with its numbers; the chunks of a WAV and their limit; the frames of an MP3, the ID3v2 tag and the 64 KiB
# of the search; the first page and the first packet of an Ogg; the kinds that are not known and each header that is
# cut; and the audio files in the check and the import, each one checked in the index with the code of its kind and the
# numbers of its header, the warning of a content that is not the one of its extension, and the hash of each folder
# with audio files, with the folder of the plan; and the part of the audio files in the summaries and in the written
# report, by kind, by channels and by sample rate, with their warnings, which do not change the exit code.
# CA-01 of slice 8: the report and the summaries with something in every part, fixed whole, and the text that the
# messages of every area share. CA-07 of slice 8: the reading of the attributes of the maps, with the two synthetic
# files of the knowledge center (KnowledgeCenterAttributes.hpp), with 1 and with 2 bytes for each cell, and each refusal
# and each warning. CA-08 of slice 8: the conversion of the attributes to the cell grid of the engine, read again, and
# their name in the cache; and the attributes in the check and the import, with the import over a cache of slice 7, the
# second import and the import cut in the middle, and the exit code of attributes that fail. CA-09 of slice 8: the part
# of the attributes in the summaries and in the written report, by bytes per cell, with a line for each map, with the
# cells that the client and the server let be walked on, and their warnings. CA-06 of slice 10: the one rule of the
# number of a path, in the three kinds of path that have one; the warnings of the attributes that the original game
# never opens; and the conversion version 3, which gives them also to a file that did not change. CA-10 of slice 10:
# the reading of the ground of the maps, with the synthetic file of the knowledge center (KnowledgeCenterGround.hpp),
# plain and encrypted, the place of each layer, and each refusal and each warning. CA-12 of slice 10: which .map are
# opened and their name in the cache; the conversion of the ground to the tile grid of the engine, read again, with the
# cells of each texture and the ones where they mix; the ground in the check and the import, with the second import, a
# ground that fails and the import cut in the middle, also over a cache of the conversion version 2; and the part of
# the ground in the summaries and in the written report, with its warnings and the exit code of a ground that fails.
nexum_add_tests(muimport_tests
    SOURCES
        ApproximateNormalsTest.cpp
        AttributeConversionTest.cpp
        AttributeFileTest.cpp
        AudioFileTest.cpp
        AudioFoldersTest.cpp
        BuxTest.cpp
        CacheFolderTest.cpp
        CacheNamesTest.cpp
        CommandsTest.cpp
        FileConversionTest.cpp
        GroundConversionTest.cpp
        GroundFileTest.cpp
        HeightConversionTest.cpp
        HeightFileTest.cpp
        ImportReportTest.cpp
        InstallationCheckTest.cpp
        InstallationFingerprintTest.cpp
        InstallationImportTest.cpp
        InstallationTest.cpp
        JpegTextureTest.cpp
        MapCipherTest.cpp
        MaterialTagReadingTest.cpp
        MessageTextTest.cpp
        ModelConversionTest.cpp
        ModelCountsTest.cpp
        ModelFileTest.cpp
        Mp3FileTest.cpp
        NameEscapingTest.cpp
        OggFileTest.cpp
        OptionsTest.cpp
        PathNumberTest.cpp
        SourceModelTest.cpp
        TableCheckTest.cpp
        TableChecksumTest.cpp
        TableProfileTest.cpp
        TableQuantityTest.cpp
        TextureConversionTest.cpp
        TgaTextureTest.cpp
        WavFileTest.cpp
    DEPS muimport_formats muimport_output muimport_tool Nexum::Animation Nexum::Platform nexum_test_paths)

# CA-13 of slice 3: the glTF of the export, read by cgltf, which parses the .glb, loads its binary chunk and validates
# it: the pose and the keys of the knowledge center in the axes of glTF, the normals, the meshes, the materials and
# their PNG images; and the command export, in caches of the tests written in the build folder, with the search of the
# textures, the meshes left out, the warnings and the exit codes. CA-09 of slice 4: at every key of every clip, each
# bone of the glTF is where the pose of Engine/Animation places it. cgltf exists only in these tests (ADR 0044): its
# folder is a system one, so the warnings of its code are not ours. It is a single header, and its code comes in where
# CGLTF_IMPLEMENTATION is defined: only in GltfExportTest.cpp, so the other file sees only the declarations.
nexum_add_tests(muimport_gltf_tests
    SOURCES
        GltfExportTest.cpp
        ModelExportTest.cpp
    DEPS muimport_formats muimport_output muimport_tool Nexum::Animation Nexum::Platform nexum_test_paths)
target_include_directories(muimport_gltf_tests SYSTEM PRIVATE "${CGLTF_INCLUDE_DIRS}")
set_source_files_properties(GltfExportTest.cpp PROPERTIES COMPILE_DEFINITIONS CGLTF_IMPLEMENTATION)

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

# CA-11 of slice 7: the real files of the game against the numbers that the knowledge center measured: the 48 heights of
# the maps, the data tables with and without a profile, and the audio files, with the hash of each of their folders.
# CA-12 of slice 10: the ground of the 49 maps, with the cells of each texture of Lorencia, the .map that stay closed,
# and a second import of the ground that does nothing again, into a cache of the test in the build folder. It runs only
# on the computer of the developer, with the data folder of the installation in NEXUM_REAL_DATA; without it, as in the
# verify and in the CI, the program writes that it is skipped, and CTest reports it as skipped, never as passed. It
# leaves the models and the textures out, whose conversion takes minutes.
nexum_add_tests(muimport_real_data_tests
    SOURCES RealDataTest.cpp
    DEPS muimport_formats muimport_output muimport_tool Nexum::Assets Nexum::Platform nexum_test_paths
    LABELS real-data)
set_tests_properties(muimport_real_data_tests PROPERTIES SKIP_REGULAR_EXPRESSION "skipped: NEXUM_REAL_DATA")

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

# CA-05 and CA-10 of slice 7: the fuzz target of the heights of the maps reads any bytes in each of the three modes
# that a folder may give, and converts the heights of each reading it accepts, writes them as the height grid of the
# engine and reads them back. Its seeds, all of them content of the Nexum's own, run here as a test on every system.
nexum_add_fuzz_target(muimport_ozb
    SOURCES HeightFuzzTest.cpp
    SEEDS "${CMAKE_CURRENT_SOURCE_DIR}/FuzzSeeds/Height"
    DEPS muimport_formats muimport_tool)

# CA-07 and CA-18 of slice 8: the fuzz target of the attributes of the maps reads any bytes in folders with and without
# a control cell, and the reading keeps its promises: what it accepts, the low byte of each cell and its warnings. It
# converts the attributes of each reading it accepts, writes them as the cell grid of the engine and reads them back.
# Its seeds, all of them content of the Nexum's own, run here as a test on every system.
nexum_add_fuzz_target(muimport_att
    SOURCES AttributeFuzzTest.cpp
    SEEDS "${CMAKE_CURRENT_SOURCE_DIR}/FuzzSeeds/Attributes"
    DEPS muimport_formats muimport_tool)

# CA-10 of slice 10: the fuzz target of the ground of the maps reads any bytes, as a file of the installation and
# spread over the contents of a whole file, in the folder of its map number and in others, and the reading keeps its
# promises: what it accepts, every byte of the three layers, and its reasons and warnings. Since CA-12, it converts
# each ground that the reading accepts, writes it as the tile grid of the engine and reads it back. Its seeds, all of
# them content of the Nexum's own, run here as a test on every system.
nexum_add_fuzz_target(muimport_map
    SOURCES GroundFuzzTest.cpp
    SEEDS "${CMAKE_CURRENT_SOURCE_DIR}/FuzzSeeds/Ground"
    DEPS muimport_formats muimport_tool)

# CA-07 and CA-10 of slice 7: the fuzz target of the data tables checks any bytes against each of the 31 profiles, and
# the check keeps its promises: the quantities of the header, the records, the checksums and the warnings, and a file
# the same as its profile is no longer the same with a byte more or a byte less. Its seeds, all of them content of the
# Nexum's own, run here as a test on every system.
nexum_add_fuzz_target(muimport_tables
    SOURCES TableFuzzTest.cpp
    SEEDS "${CMAKE_CURRENT_SOURCE_DIR}/FuzzSeeds/Table"
    DEPS muimport_formats)

# CA-09 and CA-10 of slice 7: the fuzz target of the audio files identifies any bytes by their content, and the
# identification keeps its promises: the kind from the first bytes, the numbers of each kind and no others, its
# warnings, the numbers of a WAV, of an MP3 and of an Ogg Vorbis where the file has them, and nothing read after
# the header of a whole WAV or of an Ogg Vorbis. Its seeds, all of them content of the Nexum's own, run here as a
# test on every system.
nexum_add_fuzz_target(muimport_audio
    SOURCES AudioFuzzTest.cpp
    SEEDS "${CMAKE_CURRENT_SOURCE_DIR}/FuzzSeeds/Audio"
    DEPS muimport_formats)
