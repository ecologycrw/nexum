#pragma once

// What the parts of the report share: how they write a line, a list and a number, the counts and the warnings
// of an entry of the index, and how the files that are only converted or fail ended.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "Nexum/Assets/CacheIndex.hpp"

namespace muimport::report {

void AddLine(std::string& text, std::string_view line);

// A title and one line for each item, or "none".
void AddList(std::string& text, std::string_view title, const std::vector<std::string>& items);

[[nodiscard]] std::string Number(std::uint64_t value);

// "1 file" or "2 files".
[[nodiscard]] std::string Files(std::uint64_t count);

// The sum, which stops at the largest number instead of turning around: the counts of a previous index come
// from outside.
[[nodiscard]] std::uint64_t Plus(std::uint64_t sum, std::uint64_t value);

// The value of a count of an entry, and nothing when the index keeps none with that name.
[[nodiscard]] std::optional<std::uint64_t> CountOf(const nexum::assets::CacheEntry& entry,
                                                   std::string_view name);

// Whether a file was refused or failed.
[[nodiscard]] bool Ended(const nexum::assets::CacheEntry& entry);

// The warnings of an entry: every message but the reason of a refusal or of a failure, which comes last.
[[nodiscard]] std::size_t WarningCount(const nexum::assets::CacheEntry& entry);

// A line for each warning of an entry, with its file, in the order of its messages.
[[nodiscard]] std::vector<std::string> WarningLines(const nexum::assets::CacheEntry& entry);

// Whether the import kept the entry `at` from the previous one. `kept` has the flags of KeptFlags
// (FilesPart.hpp), and is null in a check.
[[nodiscard]] bool IsKept(const std::vector<bool>* kept, std::size_t at);

// How one file of a kind that is always converted or fails ended in an import, with the words of
// ConversionOutcomes::Text.
[[nodiscard]] std::string_view EndText(nexum::assets::CacheOutcome outcome, bool keptBefore) noexcept;

// How the files of a kind that is always converted or fails ended, the heights, the attributes and the ground
// of the maps: the ones converted in this import, which in a check are all the converted ones; the converted
// ones kept from the previous import; the failed ones, the kept ones included, because a file that failed
// fails every import until it changes; and the ones with another outcome, which the conversion never gives
// and only a previous index can keep, so that every file counts.
struct ConversionOutcomes {
    std::uint64_t converted = 0;
    std::uint64_t kept = 0;
    std::uint64_t failed = 0;
    std::uint64_t other = 0;

    void Add(nexum::assets::CacheOutcome outcome, bool keptBefore);

    // The text of an import, with the kept files, or of a check (`import` false), without them.
    [[nodiscard]] std::string Text(bool import) const;

    friend bool operator==(const ConversionOutcomes&, const ConversionOutcomes&) = default;
};

} // namespace muimport::report
