#pragma once

// The files that every authoring tool of MuClient reads before its first frame, only in the development build
// (INV-06): the folder of the converted cache, the only one that the tools read (INV-08), and the data of the
// characters and of the monsters, from the folder data next to the program, which the build copies from
// Games/MuOnline/Data. The model viewer (ViewerApp.hpp) and the map tool (MapApp.hpp) read them here, the
// same way.

#include <memory>
#include <string_view>

#include "Mu/App/ClientOptions.hpp"
#include "Mu/Characters/CharactersData.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/Logger.hpp"

namespace mu::app {

// How the log names a tool.
struct ToolName {
    // The category of the lines about the tool.
    nexum::debug::LogCategory category;
    // The tool in the middle of a line, such as "the viewer".
    std::string_view name;
};

// Mounts the folder of --cache in a VFS, listing its files once. Writes to the log what the listing did not
// follow. Refuses, with the reason, a folder that cannot be listed and a cache that the VFS cannot mount. The
// options went through ParseClientOptions, with --authoring and --cache.
[[nodiscard]] nexum::core::Result<std::unique_ptr<nexum::assets::Vfs>>
OpenToolCache(const ClientOptions& options, const ToolName& tool, nexum::debug::Logger& log);

// Mounts the folder data next to the program in `vfs`, under the cache that `vfs` may have, and reads the
// data of the characters from it (Mu/Viewer/CharactersFile.hpp), before the first frame (INV-06): a window
// reads them into the VFS of its cache, and the capture with the tools into a VFS of its own (CA-13 of slice
// 6). Writes to the log how many actions, classes, monster models and monsters the data have, or, as a
// warning, why there are none. Returns the data, or why there are none, for the panels that show them: a
// folder of the program that the system cannot give, a folder data that cannot be opened or mounted, and the
// refusals of ReadCharactersFile.
[[nodiscard]] nexum::core::Result<characters::CharactersData>
ReadDataOfCharacters(nexum::assets::Vfs& vfs, const ToolName& tool, nexum::debug::Logger& log);

} // namespace mu::app
