#include "CountsPart.hpp"

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>

#include "AttributesPart.hpp"
#include "AudioPart.hpp"
#include "GroundPart.hpp"
#include "HeightsPart.hpp"
#include "MuImport/Convert/ModelCounts.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "ReportText.hpp"
#include "TablesPart.hpp"

namespace muimport::report {

namespace {

using app::InstallationCheck;
using nexum::assets::CacheEntry;

// The sum of a count and the files that have it.
struct CountSum {
    std::uint64_t total = 0;
    std::uint64_t files = 0;
};

void AddCountLine(std::string& text, std::string_view name, const CountSum& sum) {
    AddLine(text, "  " + std::string(name) + ": " + Number(sum.total) + ", in " + Files(sum.files));
}

using CountSums = std::map<std::string, CountSum, std::less<>>;

// The sum of each count that no other part of the report shows, by name.
[[nodiscard]] CountSums CountsOfModels(const InstallationCheck& check) {
    CountSums sums;
    for (const CacheEntry& entry : check.entries) {
        for (const auto& count : entry.counts) {
            if (IsHeightBits(entry, count) || IsAttributeCount(entry, count) || IsGroundCount(entry, count) ||
                IsTableCount(entry, count) || IsAudioCount(entry, count)) {
                continue;
            }
            CountSum& sum = sums[count.name];
            sum.total = Plus(sum.total, count.value);
            ++sum.files;
        }
    }
    return sums;
}

} // namespace

void AddCounts(std::string& text, const InstallationCheck& check) {
    CountSums sums = CountsOfModels(check);
    AddLine(text, "The counts of the models:");
    for (const std::string_view name : convert::kModelCountNames) {
        const auto found = sums.find(name);
        AddCountLine(text, name, found == sums.end() ? CountSum{} : found->second);
        if (found != sums.end()) {
            sums.erase(found);
        }
    }
    for (const auto& [name, sum] : sums) {
        AddCountLine(text, name, sum);
    }
}

} // namespace muimport::report
