#pragma once

// The part of the ground of the maps in the report (the plan of slice 10, "O chão no cache", "O relatório",
// and CA-12).

#include <string>
#include <vector>

#include "MuImport/App/InstallationCheck.hpp"
#include "Nexum/Assets/CacheIndex.hpp"

namespace muimport::report {

// Whether a count of an entry is one that the ground of a map keeps in the index (CountGround of
// GroundConversion.hpp), which is not among the counts of the models.
[[nodiscard]] bool IsGroundCount(const nexum::assets::CacheEntry& entry,
                                 const nexum::assets::CacheCount& count);

// The ground of all the maps, by outcome, as the summaries show it. `kept` has a flag for each entry of an
// import, and is null in a check.
void AddGroundTotals(std::string& text, const app::InstallationCheck& check, const std::vector<bool>* kept);

// The whole part, as the report of an import shows it: the totals; for each map, in the order of the numbers
// of its folder, how it ended and the cells where its two textures mix, and then a line for each layer, with
// the cells of each texture, where the index keeps them; and the warnings of each file, in the order of the
// files.
void AddGround(std::string& text, const app::InstallationCheck& check, const std::vector<bool>& kept);

} // namespace muimport::report
