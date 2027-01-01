#include "MapFiles.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "ReportText.hpp"

namespace muimport::report {

std::vector<MapFile> MapFilesOf(const app::InstallationCheck& check,
                                std::optional<MapFileNumbers> (*numbersOf)(std::string_view)) {
    std::vector<MapFile> files;
    for (std::size_t at = 0; at < check.entries.size(); ++at) {
        if (const std::optional<MapFileNumbers> numbers = numbersOf(check.entries[at].source)) {
            files.push_back(MapFile{.numbers = *numbers, .entry = at});
        }
    }
    return files;
}

std::vector<MapFile> ByNumbers(std::vector<MapFile> files) {
    std::ranges::stable_sort(files, {}, &MapFile::numbers);
    return files;
}

std::vector<std::string> WarningsOfMapFiles(const app::InstallationCheck& check,
                                            const std::vector<MapFile>& files) {
    std::vector<std::string> warnings;
    for (const MapFile& file : files) {
        std::ranges::move(WarningLines(check.entries[file.entry]), std::back_inserter(warnings));
    }
    return warnings;
}

} // namespace muimport::report
