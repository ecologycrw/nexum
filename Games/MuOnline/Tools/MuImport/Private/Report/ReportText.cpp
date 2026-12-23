#include "ReportText.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

#include "MuImport/Text/MessageText.hpp"

namespace muimport::report {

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

} // namespace muimport::report
