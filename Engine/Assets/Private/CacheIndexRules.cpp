#include "CacheIndexRules.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

#include "Text.hpp"

namespace nexum::assets {

namespace {

using core::MakeError;
using core::Result;

// The largest number that a field of 2 bytes holds: the counts and the messages of an entry. The entries need
// no limit of their own: 2^32 entries of at least 58 bytes are far past kLargestCacheIndex.
constexpr std::size_t kMostOfTwoBytes = std::numeric_limits<std::uint16_t>::max();

// "entry 2".
[[nodiscard]] std::string Numbered(std::string_view item, std::size_t index) {
    return std::string(item) + " " + std::to_string(index);
}

// Each part between the slashes. An empty part would make the path absolute or join two parts, and "." and
// ".." would leave the folder the path is relative to.
[[nodiscard]] Result<void> CheckParts(std::string_view path, const std::string& what) {
    std::size_t start = 0;
    bool more = true;
    while (more) {
        const std::size_t slash = path.find('/', start);
        more = slash != std::string_view::npos;
        const std::size_t end = more ? slash : path.size();
        const std::string_view part = path.substr(start, end - start);
        if (part.empty()) {
            return MakeError(what + " has an empty part at its byte " + std::to_string(start));
        }
        if (part == "." || part == "..") {
            return MakeError(what + " has the part " + std::string(part) + " at its byte " +
                             std::to_string(start));
        }
        start = end + 1;
    }
    return {};
}

[[nodiscard]] bool IsKnown(CacheOutcome outcome) noexcept {
    switch (outcome) {
    case CacheOutcome::Converted:
    case CacheOutcome::OtherContent:
    case CacheOutcome::Refused:
    case CacheOutcome::Failed:
    case CacheOutcome::Checked:
        return true;
    }
    return false;
}

[[nodiscard]] bool IsKnown(CacheResultKind kind) noexcept {
    switch (kind) {
    case CacheResultKind::None:
    case CacheResultKind::Model:
    case CacheResultKind::Texture:
    case CacheResultKind::HeightField:
    case CacheResultKind::CellField:
    case CacheResultKind::TileField:
        return true;
    }
    return false;
}

// The bytes of `here` come after the bytes of `before`. A std::string compares its bytes as unsigned char
// (std::char_traits<char>), so the order is the same on every system, and UTF-8 comes after ASCII.
// `repeated` and `outOfOrder` give the reason of each fault.
template <typename Repeated, typename OutOfOrder>
[[nodiscard]] Result<void> CheckAfter(const std::string& before, const std::string& here, Repeated repeated,
                                      OutOfOrder outOfOrder) {
    const int order = here.compare(before);
    if (order == 0) {
        return MakeError(repeated());
    }
    if (order < 0) {
        return MakeError(outOfOrder());
    }
    return {};
}

// The outcome, the kind of the result and the result itself, which only a converted entry has.
[[nodiscard]] Result<void> CheckResult(const CacheEntry& entry, const std::string& name) {
    if (!IsKnown(entry.outcome)) {
        return MakeError(name + " has the outcome " + std::to_string(static_cast<unsigned>(entry.outcome)) +
                         ", which is unknown");
    }
    if (!IsKnown(entry.resultKind)) {
        return MakeError(name + " has the result kind " +
                         std::to_string(static_cast<unsigned>(entry.resultKind)) + ", which is unknown");
    }
    const bool converted = entry.outcome == CacheOutcome::Converted;
    const bool hasResult = entry.resultKind != CacheResultKind::None;
    if (converted && !hasResult) {
        return MakeError(name + " is converted, but has no result");
    }
    if (!converted && hasResult) {
        return MakeError(name + " is not converted, but has a result");
    }
    if (hasResult) {
        return CheckCachePath(entry.result, "the result path of " + name);
    }
    if (!entry.result.empty()) {
        return MakeError(name + " has no result, but has a result path");
    }
    if (entry.resultSize != 0) {
        return MakeError(name + " has no result, but has a result size of " +
                         std::to_string(entry.resultSize));
    }
    return {};
}

// The name of a count of the entry `name` after the name of the count before it.
[[nodiscard]] Result<void> CheckCountAfter(const std::string& before, const std::string& here,
                                           const std::string& name) {
    return CheckAfter(
        before, here, [&] { return name + " repeats the count " + here; },
        [&] {
            return name + " has the count " + here + " after the count " + before +
                   ", out of the order of the bytes";
        });
}

[[nodiscard]] Result<void> CheckCounts(const std::vector<CacheCount>& counts, const std::string& name) {
    if (counts.size() > kMostOfTwoBytes) {
        return MakeError(name + " has " + std::to_string(counts.size()) + " counts, more than " +
                         std::to_string(kMostOfTwoBytes));
    }
    for (std::size_t index = 0; index < counts.size(); ++index) {
        const std::string& here = counts[index].name;
        if (auto text =
                CheckText(here, kLongestShortText, "the name of " + Numbered("count", index) + " of " + name);
            !text) {
            return text;
        }
        if (index > 0) {
            if (auto order = CheckCountAfter(counts[index - 1].name, here, name); !order) {
                return order;
            }
        }
    }
    return {};
}

[[nodiscard]] Result<void> CheckMessages(const std::vector<std::string>& messages, const std::string& name) {
    if (messages.size() > kMostOfTwoBytes) {
        return MakeError(name + " has " + std::to_string(messages.size()) + " messages, more than " +
                         std::to_string(kMostOfTwoBytes));
    }
    for (std::size_t index = 0; index < messages.size(); ++index) {
        if (auto text =
                CheckText(messages[index], kLongestLongText, Numbered("message", index) + " of " + name);
            !text) {
            return text;
        }
    }
    return {};
}

[[nodiscard]] Result<void> CheckEntry(const std::vector<CacheEntry>& entries, std::size_t index) {
    const CacheEntry& entry = entries[index];
    const std::string name = Numbered("entry", index);
    if (auto source = CheckCachePath(entry.source, "the source path of " + name); !source) {
        return source;
    }
    if (index > 0) {
        const std::string& before = entries[index - 1].source;
        if (auto order = CheckAfter(
                before, entry.source,
                [&] {
                    return name + " repeats the source path " + before + " of " +
                           Numbered("entry", index - 1);
                },
                [&] {
                    return name + " has the source path " + entry.source + " after " + before +
                           ", out of the order of the bytes";
                });
            !order) {
            return order;
        }
    }
    if (auto result = CheckResult(entry, name); !result) {
        return result;
    }
    if (auto counts = CheckCounts(entry.counts, name); !counts) {
        return counts;
    }
    return CheckMessages(entry.messages, name);
}

// Two entries with the same result would have one of them overwrite the other in the cache.
[[nodiscard]] Result<void> CheckResultsOnce(const std::vector<CacheEntry>& entries) {
    std::vector<std::size_t> withResult;
    for (std::size_t index = 0; index < entries.size(); ++index) {
        if (entries[index].resultKind != CacheResultKind::None) {
            withResult.push_back(index);
        }
    }
    // Stable, so of two entries with the same result the first one comes first.
    std::ranges::stable_sort(withResult, [&entries](std::size_t left, std::size_t right) {
        return entries[left].result < entries[right].result;
    });
    for (std::size_t place = 1; place < withResult.size(); ++place) {
        const std::size_t first = withResult[place - 1];
        const std::size_t second = withResult[place];
        if (entries[first].result == entries[second].result) {
            return MakeError("entries " + std::to_string(first) + " and " + std::to_string(second) +
                             " have the same result path " + entries[first].result);
        }
    }
    return {};
}

} // namespace

Result<void> CheckCachePath(std::string_view path, std::string_view what) {
    if (auto text = CheckText(path, kLongestLongText, what); !text) {
        return text;
    }
    const std::string name(what);
    if (path.empty()) {
        return MakeError(name + " is empty");
    }
    if (const std::size_t at = path.find_first_of("\\:"); at != std::string_view::npos) {
        return MakeError(name + " has the character " + path[at] + " at its byte " + std::to_string(at));
    }
    return CheckParts(path, name);
}

Result<void> CheckCacheIndexSize(std::size_t size) {
    if (size > kLargestCacheIndex) {
        return MakeError("the index has " + std::to_string(size) + " bytes, more than " +
                         std::to_string(kLargestCacheIndex));
    }
    return {};
}

Result<void> CheckCacheIndex(const CacheIndex& index) {
    for (std::size_t entry = 0; entry < index.entries.size(); ++entry) {
        if (auto checked = CheckEntry(index.entries, entry); !checked) {
            return checked;
        }
    }
    return CheckResultsOnce(index.entries);
}

} // namespace nexum::assets
