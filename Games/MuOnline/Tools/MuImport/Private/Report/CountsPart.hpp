#pragma once

// The part of the counts of the models in the report (ModelCounts.hpp).

#include <string>

#include "MuImport/App/InstallationCheck.hpp"

namespace muimport::report {

// Each count of the models, in the order of ModelCounts.hpp, and then any other name that a previous index
// kept, in the order of its bytes. The bits of the heights of the maps are in the part of the heights, the
// counts of their attributes in the part of the attributes, the ones of their ground in the part of the
// ground, the ones of the data tables in the part of the tables, and the ones of the audio files in their
// part.
void AddCounts(std::string& text, const app::InstallationCheck& check);

} // namespace muimport::report
