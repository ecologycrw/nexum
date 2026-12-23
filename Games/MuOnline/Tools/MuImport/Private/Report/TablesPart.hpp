#pragma once

// The part of the data tables in the report (the plan of slice 7, "O relatório").

#include <string>

#include "MuImport/App/InstallationCheck.hpp"
#include "Nexum/Assets/CacheIndex.hpp"

namespace muimport::report {

// Whether a count of an entry is one that a data table keeps in the index: this part shows it, from the check
// of the table.
[[nodiscard]] bool IsTableCount(const nexum::assets::CacheEntry& entry,
                                const nexum::assets::CacheCount& count);

// Each table found, by profile and language, with its path and the numbers and the differences of the check
// of its bytes in this command (InstallationCheck::tables), or the same as its profile; the profiles and
// languages without a file, with the path of the profile, without the minimap, which each map has or not; and
// the .bmd that are not models and the .cws, without a profile, by path. With `withItems` false, only the
// title of each list, with its counts.
void AddTables(std::string& text, const app::InstallationCheck& check, bool withItems);

} // namespace muimport::report
