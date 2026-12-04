#pragma once

// The command line of muimport (the spec of slice 3, "Como o dono testa"): a command and its options. For now
// there are the commands check and import; export comes with its task (specs/0003-importador/tasks.md).
//
// On Windows, the arguments come in the code page of the system, as main receives them, and so do the paths
// of the folders (docs/TECH_DEBT.md, TD-0013).

#include <cstdint>
#include <filesystem>
#include <span>
#include <string_view>

#include "Nexum/Core/Result.hpp"

namespace muimport::app {

enum class Command : std::uint8_t {
    // Reads and checks every file of the installation, as the import does, and shows the size the cache would
    // have, without writing anything (CA-11 of slice 3).
    Check,
    // Converts the files of the installation into the cache, and writes its index (CA-11 of slice 3).
    Import,
};

struct Options {
    Command command = Command::Check;
    // The folder of the installation of the game, which the importer only reads.
    std::filesystem::path data;
    // The folder of the cache, for the import; empty for the check.
    std::filesystem::path cache;
};

// How to call muimport, for the error output.
inline constexpr std::string_view kUsage = "Usage: muimport check --data FOLDER\n"
                                           "       muimport import --data FOLDER --cache FOLDER\n";

// Reads the command line. The first argument is the name of the program, and the second the command. Each
// option comes once, with its value in the next argument, in any order after the command.
[[nodiscard]] nexum::core::Result<Options> ParseOptions(std::span<const std::string_view> arguments);

} // namespace muimport::app
