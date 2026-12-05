#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "CacheIndexLayout.hpp"
#include "CacheIndexRules.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Core/ByteReader.hpp"
#include "Text.hpp"

namespace nexum::assets {

namespace {

using core::ByteReader;
using core::MakeError;
using core::Result;
namespace layout = cache_index_layout;

// The header.

[[nodiscard]] Result<void> ReadVersions(ByteReader& reader, CacheIndex& index) {
    const auto format = reader.Read<std::uint16_t>("the format version");
    if (!format) {
        return tl::unexpected(format.error());
    }
    if (*format != kCacheIndexFormatVersion) {
        return MakeError("the format version " + std::to_string(*format) +
                         " is unknown: this Nexum reads the version " +
                         std::to_string(kCacheIndexFormatVersion));
    }
    const auto reserved = reader.Read<std::uint16_t>("the reserved field of the header");
    if (!reserved) {
        return tl::unexpected(reserved.error());
    }
    if (*reserved != 0) {
        return MakeError("the reserved field of the header is " + std::to_string(*reserved) + ", not 0");
    }
    const auto conversion = reader.Read<std::uint32_t>("the conversion version");
    if (!conversion) {
        return tl::unexpected(conversion.error());
    }
    index.conversionVersion = *conversion;
    return {};
}

// The entry count, checked against the bytes that are left before any memory is asked for the entries.
[[nodiscard]] Result<std::size_t> ReadHeader(ByteReader& reader, CacheIndex& index) {
    const auto mark = reader.ReadBytes(layout::kMark.size(), "the mark");
    if (!mark || !std::ranges::equal(*mark, layout::kMark)) {
        return MakeError("the data does not start with the mark NXCACHE");
    }
    if (auto versions = ReadVersions(reader, index); !versions) {
        return tl::unexpected(versions.error());
    }
    const auto count = reader.Read<std::uint32_t>("the entry count");
    if (!count) {
        return tl::unexpected(count.error());
    }
    if (auto fits = reader.CheckFits(*count, layout::kSmallestEntry, "the entries"); !fits) {
        return tl::unexpected(fits.error());
    }
    return std::size_t{*count};
}

// An entry.

[[nodiscard]] Result<void> ReadSource(ByteReader& reader, const std::string& name, CacheEntry& entry) {
    auto path = ReadLongText(reader, "the source path of " + name);
    if (!path) {
        return tl::unexpected(path.error());
    }
    entry.source = std::move(*path);
    const auto size = reader.Read<std::uint64_t>("the source size of " + name);
    if (!size) {
        return tl::unexpected(size.error());
    }
    entry.sourceSize = *size;
    const auto hash = reader.ReadBytes(entry.sourceHash.bytes.size(), "the SHA-256 of the source of " + name);
    if (!hash) {
        return tl::unexpected(hash.error());
    }
    std::ranges::copy(*hash, entry.sourceHash.bytes.begin());
    return {};
}

// The outcome and the kind as they come: the rules refuse the values that are unknown.
[[nodiscard]] Result<void> ReadResult(ByteReader& reader, const std::string& name, CacheEntry& entry) {
    const auto outcome = reader.Read<std::uint8_t>("the outcome of " + name);
    if (!outcome) {
        return tl::unexpected(outcome.error());
    }
    entry.outcome = static_cast<CacheOutcome>(*outcome);
    const auto kind = reader.Read<std::uint8_t>("the result kind of " + name);
    if (!kind) {
        return tl::unexpected(kind.error());
    }
    entry.resultKind = static_cast<CacheResultKind>(*kind);
    auto path = ReadLongText(reader, "the result path of " + name);
    if (!path) {
        return tl::unexpected(path.error());
    }
    entry.result = std::move(*path);
    const auto size = reader.Read<std::uint64_t>("the result size of " + name);
    if (!size) {
        return tl::unexpected(size.error());
    }
    entry.resultSize = *size;
    return {};
}

// A number of items of an entry, checked against the bytes that are left before any memory is asked for them.
[[nodiscard]] Result<std::size_t> ReadNumber(ByteReader& reader, const std::string& items,
                                             std::size_t itemSize, const std::string& name) {
    const auto count = reader.Read<std::uint16_t>("the number of " + items + " of " + name);
    if (!count) {
        return tl::unexpected(count.error());
    }
    if (auto fits = reader.CheckFits(*count, itemSize, "the " + items + " of " + name); !fits) {
        return tl::unexpected(fits.error());
    }
    return std::size_t{*count};
}

[[nodiscard]] Result<void> ReadCounts(ByteReader& reader, const std::string& name, CacheEntry& entry) {
    const auto number = ReadNumber(reader, "counts", layout::kSmallestCount, name);
    if (!number) {
        return tl::unexpected(number.error());
    }
    entry.counts.reserve(*number);
    for (std::size_t index = 0; index < *number; ++index) {
        const std::string count = "count " + std::to_string(index) + " of " + name;
        auto countName = ReadShortText(reader, "the name of " + count);
        if (!countName) {
            return tl::unexpected(countName.error());
        }
        const auto value = reader.Read<std::uint64_t>("the value of " + count);
        if (!value) {
            return tl::unexpected(value.error());
        }
        entry.counts.push_back(CacheCount{.name = std::move(*countName), .value = *value});
    }
    return {};
}

[[nodiscard]] Result<void> ReadMessages(ByteReader& reader, const std::string& name, CacheEntry& entry) {
    const auto number = ReadNumber(reader, "messages", layout::kSmallestMessage, name);
    if (!number) {
        return tl::unexpected(number.error());
    }
    entry.messages.reserve(*number);
    for (std::size_t index = 0; index < *number; ++index) {
        auto message = ReadLongText(reader, "message " + std::to_string(index) + " of " + name);
        if (!message) {
            return tl::unexpected(message.error());
        }
        entry.messages.push_back(std::move(*message));
    }
    return {};
}

[[nodiscard]] Result<CacheEntry> ReadEntry(ByteReader& reader, std::size_t index) {
    const std::string name = "entry " + std::to_string(index);
    CacheEntry entry;
    if (auto source = ReadSource(reader, name, entry); !source) {
        return tl::unexpected(source.error());
    }
    if (auto result = ReadResult(reader, name, entry); !result) {
        return tl::unexpected(result.error());
    }
    if (auto counts = ReadCounts(reader, name, entry); !counts) {
        return tl::unexpected(counts.error());
    }
    if (auto messages = ReadMessages(reader, name, entry); !messages) {
        return tl::unexpected(messages.error());
    }
    return entry;
}

} // namespace

Result<CacheIndex> ParseCacheIndex(std::span<const std::byte> bytes) {
    if (auto size = CheckCacheIndexSize(bytes.size()); !size) {
        return tl::unexpected(size.error());
    }
    ByteReader reader(bytes);
    CacheIndex index;
    const auto count = ReadHeader(reader, index);
    if (!count) {
        return tl::unexpected(count.error());
    }
    index.entries.reserve(*count);
    for (std::size_t entry = 0; entry < *count; ++entry) {
        auto read = ReadEntry(reader, entry);
        if (!read) {
            return tl::unexpected(read.error());
        }
        index.entries.push_back(std::move(*read));
    }
    if (auto end = reader.CheckEnd(); !end) {
        return tl::unexpected(end.error());
    }
    if (auto rules = CheckCacheIndex(index); !rules) {
        return tl::unexpected(rules.error());
    }
    return index;
}

} // namespace nexum::assets
