#pragma once

// The command line of muimport (the spec of slice 3, "Como o dono testa"): a command and its options. The
// commands are check, import and export.
//
// On Windows, the arguments come in the code page of the system, as main receives them, and so do the paths
// of the folders and the names in the cache (docs/TECH_DEBT.md, TD-0013).

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "Nexum/Core/Result.hpp"

namespace muimport::app {

enum class Command : std::uint8_t {
    // Reads and checks every file of the installation, as the import does, and shows the size the cache would
    // have, without writing anything (CA-11 of slice 3).
    Check,
    // Converts the files of the installation into the cache, and writes its index (CA-11 of slice 3).
    Import,
    // Writes the glTF of a model of the cache, reading only the cache (CA-13 of slice 3).
    Export,
};

struct Options {
    Command command = Command::Check;
    // The folder of the installation of the game, which the importer only reads; empty for the export.
    std::filesystem::path data;
    // The folder of the cache, for the import and the export; empty for the check.
    std::filesystem::path cache;
    // For the export: the model, by its name in the cache (ModelExport.hpp), as it was given.
    std::string model;
    // For the export: the folders of textures where the textures of the materials are looked for, in the
    // order they were given; none when the option was not given.
    std::vector<std::string> textures;
    // For the export: the file of the glTF.
    std::filesystem::path out;
};

// How to call muimport, for the error output.
inline constexpr std::string_view kUsage =
    "Usage: muimport check --data FOLDER\n"
    "       muimport import --data FOLDER --cache FOLDER\n"
    "       muimport export --cache FOLDER --model NAME [--textures FOLDER]... --out FILE\n";

// Reads the command line. The first argument is the name of the program, and the second the command. Each
// option comes with its value in the next argument, in any order after the command. Each option comes once,
// except --textures, which the export takes once for each folder of textures.
[[nodiscard]] nexum::core::Result<Options> ParseOptions(std::span<const std::string_view> arguments);

} // namespace muimport::app
