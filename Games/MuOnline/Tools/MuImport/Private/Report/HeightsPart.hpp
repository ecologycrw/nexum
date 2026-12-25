#pragma once

// The part of the heights of the maps in the report (the plan of slice 7, "O relatório").

#include <string>
#include <vector>

#include "MuImport/App/InstallationCheck.hpp"
#include "Nexum/Assets/CacheIndex.hpp"

namespace muimport::report {

// Whether a count of an entry is the bits of the heights of a map, which this part shows.
[[nodiscard]] bool IsHeightBits(const nexum::assets::CacheEntry& entry,
                                const nexum::assets::CacheCount& count);

// The heights of each mode and of all, by outcome; the files of each number of bits per cell that the index
// keeps (kCountHeightBits); and the warnings of each file, in the order of the files. `kept` has a flag for
// each entry of an import, and is null in a check.
void AddHeights(std::string& text, const app::InstallationCheck& check, const std::vector<bool>* kept);

} // namespace muimport::report
