#pragma once

// The files of the maps among the entries of an installation, whose paths have the number of a folder and the
// one of a file: what the parts of the attributes and of the ground of the maps in the report do alike.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "MuImport/App/InstallationCheck.hpp"

namespace muimport::report {

// The number of the folder of a map and the one of its file, in this order.
using MapFileNumbers = std::pair<std::uint32_t, std::uint32_t>;

// The file of a map among the entries, by the numbers of its path.
struct MapFile {
    MapFileNumbers numbers;
    // Its position in InstallationCheck::entries.
    std::size_t entry = 0;
};

// The files of the maps of one kind, in the order of the entries: the ones for whose paths `numbersOf` gives
// numbers.
[[nodiscard]] std::vector<MapFile> MapFilesOf(const app::InstallationCheck& check,
                                              std::optional<MapFileNumbers> (*numbersOf)(std::string_view));

// The files by their numbers. Two files with the same ones, whose paths differ only in the case, stay in the
// order in which they came.
[[nodiscard]] std::vector<MapFile> ByNumbers(std::vector<MapFile> files);

// A line for each warning of the files, in their order (WarningLines of ReportText.hpp).
[[nodiscard]] std::vector<std::string> WarningsOfMapFiles(const app::InstallationCheck& check,
                                                          const std::vector<MapFile>& files);

} // namespace muimport::report
