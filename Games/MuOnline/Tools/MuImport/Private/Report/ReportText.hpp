#pragma once

// What the parts of the report share: how they write a line, a list and a number, and the warnings of an
// entry of the index.

#include <cstddef>
#include <cstdint>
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

// Whether a file was refused or failed.
[[nodiscard]] bool Ended(const nexum::assets::CacheEntry& entry);

// The warnings of an entry: every message but the reason of a refusal or of a failure, which comes last.
[[nodiscard]] std::size_t WarningCount(const nexum::assets::CacheEntry& entry);

// A line for each warning of an entry, with its file, in the order of its messages.
[[nodiscard]] std::vector<std::string> WarningLines(const nexum::assets::CacheEntry& entry);

} // namespace muimport::report
