#pragma once

// The commands of muimport, as the program runs them (the spec of slice 3, CA-11 and CA-12, and "Como o dono
// testa"): muimport check --data FOLDER and muimport import --data FOLDER --cache FOLDER.
//
// Both write the fingerprint of the installation at the start and at the end, and the summary of the report
// (ImportReport.hpp); the import also writes the whole report in the cache, after the index. The output never
// shows the folder of the installation (the plan of slice 3, item 12), and the fingerprint is shown only
// there, never in the report.

#include <span>
#include <string_view>

namespace muimport::app {

// The exit codes (CA-12 of slice 3).
// The command finished, and no file failed.
inline constexpr int kExitFinished = 0;
// A file failed, a model of version 0x0E included; the command did not finish; or the installation changed
// while it ran.
inline constexpr int kExitFailed = 1;
// The command line is wrong: an unknown command or option, a folder of the installation that is not a folder,
// or a cache that is the installation, is inside it or holds it.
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
