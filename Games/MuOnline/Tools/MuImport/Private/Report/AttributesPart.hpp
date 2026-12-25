#pragma once

// The part of the attributes of the maps in the report (the plan of slice 8, "Os atributos no muimport", and
// CA-09).

#include <string>
#include <vector>

#include "MuImport/App/InstallationCheck.hpp"
#include "Nexum/Assets/CacheIndex.hpp"

namespace muimport::report {

// Whether a count of an entry is one that the attributes of a map keep in the index, which is not among the
// counts of the models.
[[nodiscard]] bool IsAttributeCount(const nexum::assets::CacheEntry& entry,
                                    const nexum::assets::CacheCount& count);

// The attributes of the maps with 1 and with 2 bytes per cell and of all, by outcome, as the summaries show
// them. The size of a file tells its bytes per cell, so a file that failed counts by them too; the ones whose
// size does not tell them, or that were not read, have a line of their own when there are any. `kept` has a
// flag for each entry of an import, and is null in a check.
void AddAttributeTotals(std::string& text, const app::InstallationCheck& check,
                        const std::vector<bool>* kept);

// The whole part, as the report of an import shows it: the totals; a line for each map, in the order of the
// numbers of its folder and of its file, with the cells that the client walks, the ones that the server lets
// be walked on and the ones that only the client walks, where the index keeps them; and the warnings of each
// file, in the order of the files.
void AddAttributes(std::string& text, const app::InstallationCheck& check, const std::vector<bool>& kept);

} // namespace muimport::report
