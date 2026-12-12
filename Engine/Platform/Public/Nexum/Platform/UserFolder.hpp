#pragma once

// The folder where a program keeps its own files on this computer, such as the layout of the windows of the
// authoring tools: one for each user and each program, outside the installation and outside the repository.

#include <filesystem>
#include <string_view>

#include "Nexum/Core/Result.hpp"

namespace nexum::platform {

// The user folder of the program, created when it does not exist yet, as an absolute path that ends with the
// folder of the program, without a separator at the end. The system decides where: on Windows,
// %APPDATA%\organization\program; on Linux, $XDG_DATA_HOME/organization/program, or
// ~/.local/share/organization/program without the variable; on macOS,
// ~/Library/Application Support/organization/program. Asking waits for the disk, so it never runs inside the
// frame (INV-06).
//
// Both names become folder names, so each one is ASCII letters, digits and spaces, not empty and without a
// space at either end: a name with a separator or with "." would put the folder somewhere else. Use the same
// organization for every program, and a program name that never changes. Refuses a name outside that rule
// with the reason, before asking the system, and a folder that the system cannot give or create with the
// reason of the system.
[[nodiscard]] core::Result<std::filesystem::path> UserFolder(std::string_view organization,
                                                             std::string_view program);

} // namespace nexum::platform
