#pragma once

// The folder of the program that runs, where its build or its installation puts the files that go with it,
// such as the folder data of the data files of a game.

#include <filesystem>

#include "Nexum/Core/Result.hpp"

namespace nexum::platform {

// The folder of the program file that runs, as an absolute path without a separator at the end, whatever the
// current folder is. A program inside an application bundle of macOS gets the Resources folder of the bundle,
// where the bundle keeps its files. The system answers from the program file itself, and the first answer may
// wait for the disk, so it never runs inside the frame (INV-06). Refuses, with the reason of the system, a
// folder that the system cannot give.
[[nodiscard]] core::Result<std::filesystem::path> ProgramFolder();

} // namespace nexum::platform
