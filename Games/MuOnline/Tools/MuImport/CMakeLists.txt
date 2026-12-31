# The importer of MU (ADR 0042 and ADR 0043): muimport reads the original files of the installation of the developer,
# converts them to the formats of the engine and writes the cache. Like every tool, it exists only in the development
# build (INV-02): the top-level CMakeLists.txt adds this folder only inside its if(NEXUM_AUTHORING) block.
#
# The areas follow the plan of slice 3 ("A organização do MuImport"): Formats reads the original files and uses only
# the core and libjpeg-turbo; Output writes the cache and the glTF with the engine alone; Convert, Report and App join them. Each
# target is born with its first source (specs/0003-importador/tasks.md). Text is only a header, the text that the
# messages of every area share (Public/MuImport/Text/MessageText.hpp), and uses nothing but the standard library.

# The readings of the original files, without converting anything: the map cipher and the BUX, the opening of the
# models and the reading of their body, the textures, with the mark MUX and the enlargement to powers of two, the
# heights of the maps, in the mode of their folder, the attributes of the cells of the maps, with 1 or 2 bytes for each
# cell, the ground of the maps, with the two textures of each cell and how they mix, the data tables: the checksum, and
# the profile of each table, known by its path, with its check, the number that a path has, and the identification of
# the audio files by their header alone, without decoding them: the WAV, the MP3 and the Ogg Vorbis, and the kind that
# is not known. The decoder of the JPEG of the textures (the TurboJPEG part of libjpeg-turbo, the only one its static
# build has on Windows) stays a private dependency: only Private/Formats/Texture/ includes it (INV-10, ADR 0033).
nexum_add_library(muimport_formats
    SOURCES
        Private/Formats/Attributes/AttributeFile.cpp
        Private/Formats/Audio/AudioFile.cpp
        Private/Formats/Audio/Mp3File.cpp
        Private/Formats/Audio/OggFile.cpp
        Private/Formats/Audio/WavFile.cpp
        Private/Formats/Crypto/Bux.cpp
        Private/Formats/Crypto/MapCipher.cpp
        Private/Formats/Ground/GroundFile.cpp
        Private/Formats/Height/HeightFile.cpp
        Private/Formats/Model/ModelFile.cpp
        Private/Formats/Model/SourceModelChecks.cpp
        Private/Formats/Model/SourceModelReading.cpp
        Private/Formats/PathNumber.cpp
        Private/Formats/Table/TableCheck.cpp
        Private/Formats/Table/TableChecksum.cpp
        Private/Formats/Table/TableProfile.cpp
        Private/Formats/Texture/JpegTexture.cpp
        Private/Formats/Texture/TextureRules.cpp
        Private/Formats/Texture/TgaTexture.cpp
    PUBLIC_DEPS Nexum::Core
    PRIVATE_DEPS libjpeg-turbo::turbojpeg-static)

# What the importer writes and reads with the engine alone, without anything of MU: the folder of the cache, with its
# results and its index; the normals that a format with one bone per vertex gets only approximately, which the glTF and
# its warning use; and the glTF of a model of the engine, with its text in JSON. The poses come from Engine/Animation.
nexum_add_library(muimport_output
    SOURCES
        Private/Output/ApproximateNormals.cpp
        Private/Output/CacheFolder.cpp
        Private/Output/GltfExport.cpp
        Private/Output/JsonWriter.cpp
    PUBLIC_DEPS Nexum::Assets Nexum::Core Nexum::Platform
    PRIVATE_DEPS Nexum::Animation)

# The conversion from the formats of MU to the data of the engine, the models, the textures, and the heights, the
# attributes and the ground of the maps, one whole file at a time, with the counts of each model, and the check of the
# data tables and the identification of the audio files, which stay in the index only, with the hash of each folder of
# audio files; the report, its summary in the terminal and the whole report in the cache, with a file for each part;
# and the commands: the options, the listing of the installation and its fingerprint, the names in the cache, the
# check, the import and the export, which finds the model and its textures in the cache. The marks of the materials
# are numbers of the MU module (Mu/Assets/MaterialTags.hpp), which the game will also read, and so are the two rules
# of walking (Mu/World/MapAttributes.hpp) that count the cells of the attributes of each map, and the one of the two
# textures of a cell (Mu/Ground/GroundCells.hpp) that counts the ones where they mix.
nexum_add_library(muimport_tool
    SOURCES
        Private/App/AudioFolders.cpp
        Private/App/CacheNames.cpp
        Private/App/Commands.cpp
        Private/App/Installation.cpp
        Private/App/InstallationCheck.cpp
        Private/App/InstallationFingerprint.cpp
        Private/App/InstallationImport.cpp
        Private/App/ModelExport.cpp
        Private/App/Options.cpp
        Private/App/SourceFiles.cpp
        Private/Convert/AttributeConversion.cpp
        Private/Convert/FileConversion.cpp
        Private/Convert/GroundConversion.cpp
        Private/Convert/HeightConversion.cpp
        Private/Convert/MaterialTagReading.cpp
        Private/Convert/ModelConversion.cpp
        Private/Convert/ModelCounts.cpp
        Private/Convert/NameEscaping.cpp
        Private/Convert/TextureConversion.cpp
        Private/Report/AttributesPart.cpp
        Private/Report/AudioPart.cpp
        Private/Report/CountsPart.cpp
        Private/Report/FilesPart.cpp
        Private/Report/GroundPart.cpp
        Private/Report/HeightsPart.cpp
        Private/Report/ImportReport.cpp
        Private/Report/MapFiles.cpp
        Private/Report/ReportText.cpp
        Private/Report/TablesPart.cpp
    PUBLIC_DEPS muimport_formats muimport_output Nexum::Assets Nexum::Platform MuOnline)

# The program: muimport check --data FOLDER, muimport import --data FOLDER --cache FOLDER and muimport export --cache
# FOLDER --model NAME [--textures FOLDER]... --out FILE (specs/0003-importador/spec.md, "Como o dono testa").
nexum_add_program(muimport
    SOURCES Private/App/Main.cpp
    DEPS muimport_tool Nexum::Platform)

add_subdirectory(Tests)
