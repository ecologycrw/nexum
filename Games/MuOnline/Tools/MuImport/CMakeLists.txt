# The importer of MU (ADR 0042 and ADR 0043): muimport reads the original files of the installation of the developer,
# converts them to the formats of the engine and writes the cache. Like every tool, it exists only in the development
# build (INV-02): the top-level CMakeLists.txt adds this folder only inside its if(NEXUM_AUTHORING) block.
#
# The areas follow the plan of slice 3 ("A organização do MuImport"): Formats reads the original files and uses only
# the core; Output writes the cache and the glTF with the engine alone; Convert, Report and App join them. Each
# target is born with its first source: muimport_output, muimport_tool and the muimport program come with the tasks
# that write them (specs/0003-importador/tasks.md).

# The readings of the original files, without converting anything: the map cipher, the opening of the models and the
# reading of their body.
nexum_add_library(muimport_formats
    SOURCES
        Private/Formats/Crypto/MapCipher.cpp
        Private/Formats/Model/ModelFile.cpp
        Private/Formats/Model/SourceModelChecks.cpp
        Private/Formats/Model/SourceModelReading.cpp
    PUBLIC_DEPS Nexum::Core)

add_subdirectory(Tests)
