#pragma once

// The data file of the characters and of the monsters, as the viewer finds it in the VFS (the plan of slice
// 6, "O arquivo de dados", and docs/adr/0050-dados-dos-personagens-e-dos-monstros.md): the build copies
// Games/MuOnline/Data to the folder data next to MuClient, which mounts that folder in the VFS, under the
// cache. The viewer reads the file once, before the first frame (INV-06), and keeps the data or why there is
// none, so the panels of the characters and of the monsters can show it while the loose models still open.

#include <string_view>

#include "Mu/Characters/CharactersData.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Core/Result.hpp"

namespace mu::viewer {

// The name of the file in the VFS, at the root of the folder data.
inline constexpr std::string_view kCharactersFileName = "characters.json";

// Reads the data of the characters from the file kCharactersFileName of the VFS. Reading waits for the disk,
// so it never runs inside the frame (INV-06). Refuses, with the reason, which names the file: a file that no
// mount has; one larger than the text the JSON reader takes (nexum::core::kJsonMaxBytes), before its content
// is read; one that cannot be read; and a text that ReadCharactersData refuses, with its reason.
[[nodiscard]] nexum::core::Result<characters::CharactersData>
ReadCharactersFile(const nexum::assets::Vfs& vfs);

} // namespace mu::viewer
