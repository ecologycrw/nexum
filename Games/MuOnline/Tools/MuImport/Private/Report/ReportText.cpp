#include "ReportText.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "MuImport/Text/MessageText.hpp"

namespace muimport::report {

using nexum::assets::CacheCount;
using nexum::assets::CacheEntry;
using nexum::assets::CacheOutcome;

void AddLine(std::string& text, std::string_view line) {
    text += line;
    text += '\n';
}

void AddList(std::string& text, std::string_view title, const std::vector<std::string>& items) {
    AddLine(text, title);
    for (const std::string& item : items) {
        AddLine(text, "  " + item);
    }
    if (items.empty()) {
        AddLine(text, "  none");
    }
}

std::string Number(std::uint64_t value) {
    return std::to_string(value);
}

std::string Files(std::uint64_t count) {
    return Counted(count, "file", "files");
}

std::uint64_t Plus(std::uint64_t sum, std::uint64_t value) {
    return value > std::numeric_limits<std::uint64_t>::max() - sum ? std::numeric_limits<std::uint64_t>::max()
                                                                   : sum + value;
}

std::optional<std::uint64_t> CountOf(const CacheEntry& entry, std::string_view name) {
    const auto found =
        std::ranges::find_if(entry.counts, [name](const CacheCount& count) { return count.name == name; });
    return found == entry.counts.end() ? std::nullopt : std::optional(found->value);
}

bool Ended(const CacheEntry& entry) {
    return entry.outcome == CacheOutcome::Refused || entry.outcome == CacheOutcome::Failed;
}

std::size_t WarningCount(const CacheEntry& entry) {
    if (!Ended(entry)) {
        return entry.messages.size();
    }
    return entry.messages.empty() ? 0 : entry.messages.size() - 1;
}

std::vector<std::string> WarningLines(const CacheEntry& entry) {
    const std::size_t count = WarningCount(entry);
    std::vector<std::string> lines;
    lines.reserve(count);
    for (std::size_t at = 0; at < count; ++at) {
        lines.push_back(entry.source + ": warning: " + entry.messages[at]);
    }
    return lines;
}

bool IsKept(const std::vector<bool>* kept, std::size_t at) {
    return kept != nullptr && at < kept->size() && (*kept)[at];
}

std::string_view EndText(CacheOutcome outcome, bool keptBefore) noexcept {
    if (outcome == CacheOutcome::Failed) {
        return "failed";
    }
    if (outcome != CacheOutcome::Converted) {
        return "with another outcome";
    }
    return keptBefore ? "kept from the previous import" : "converted in this import";
}

void ConversionOutcomes::Add(CacheOutcome outcome, bool keptBefore) {
    if (outcome == CacheOutcome::Failed) {
        ++failed;
    } else if (outcome != CacheOutcome::Converted) {
        ++other;
    } else if (keptBefore) {
        ++kept;
    } else {
        ++converted;
    }
}

std::string ConversionOutcomes::Text(bool import) const {
    std::string text = import ? Number(converted) + " converted in this import, " + Number(kept) +
                                    " kept from the previous import, "
                              : Number(converted) + " converted, ";
    text += Number(failed) + " failed";
    if (other > 0) {
        text += ", " + Number(other) + " with another outcome";
    }
    return text;
}

} // namespace muimport::report
