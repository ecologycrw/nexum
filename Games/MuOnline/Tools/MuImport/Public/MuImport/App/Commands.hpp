#pragma once

// The commands of muimport, as the program runs them (the spec of slice 3, CA-11 to CA-13, and "Como o dono
// testa"): muimport check --data FOLDER, muimport import --data FOLDER --cache FOLDER and muimport export
// --cache FOLDER --model NAME [--textures FOLDER]... --out FILE.
//
// The check and the import write the fingerprint of the installation at the start and at the end, and the
// summary of the report (ImportReport.hpp); the import also writes the whole report in the cache, after the
// index. The output never shows the folder of the installation (the plan of slice 3, item 12), and the
// fingerprint is shown only there, never in the report. The export reads only the cache (ModelExport.hpp):
// it says which meshes stay out, which textures were not found, and its warnings.

#include <span>
#include <string_view>

namespace muimport::app {

// The exit codes (CA-12 of slice 3).
// The command finished, and no file failed.
inline constexpr int kExitFinished = 0;
// A file failed, a model of version 0x0E included; the command did not finish; or the installation changed
// while it ran. For the export: the cache has no such model, or the model or a texture of the cache could not
// be read or is not valid.
inline constexpr int kExitFailed = 1;
// The command line is wrong: an unknown command or option, a folder of the installation that is not a folder,
// or a cache that is the installation, is inside it or holds it. For the export: a cache that does not exist,
// a name that does not make a path of the cache, or a glTF that would be inside the cache.
inline constexpr int kExitUsageError = 2;

// Where a command writes: its output, and its errors apart. The program writes them in the terminal, and the
// tests keep them. Each text ends with its own line end.
class CommandOutput {
public:
    CommandOutput() = default;
    CommandOutput(const CommandOutput&) = delete;
    CommandOutput& operator=(const CommandOutput&) = delete;
    CommandOutput(CommandOutput&&) = delete;
    CommandOutput& operator=(CommandOutput&&) = delete;
    virtual ~CommandOutput() = default;

    virtual void WriteOutput(std::string_view text) = 0;
    virtual void WriteError(std::string_view text) = 0;
};

// Runs the command that the arguments ask for, as main receives them, the name of the program first, and
// gives its exit code.
[[nodiscard]] int RunCommand(std::span<const std::string_view> arguments, CommandOutput& output);

} // namespace muimport::app
