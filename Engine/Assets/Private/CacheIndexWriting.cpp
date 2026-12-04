#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "CacheIndexLayout.hpp"
#include "CacheIndexRules.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Core/ByteWriter.hpp"
#include "Text.hpp"

namespace nexum::assets {

namespace {

using core::ByteWriter;
namespace layout = cache_index_layout;

// The size the file would have, counted before the rules: each text adds its bytes to the smallest size of
// its item.
[[nodiscard]] std::size_t EncodedSize(const CacheIndex& index) noexcept {
    std::size_t size = layout::kHeaderSize;
    for (const CacheEntry& entry : index.entries) {
        size += layout::kSmallestEntry + entry.source.size() + entry.result.size();
        for (const CacheCount& count : entry.counts) {
            size += layout::kSmallestCount + count.name.size();
        }
        for (const std::string& message : entry.messages) {
            size += layout::kSmallestMessage + message.size();
        }
    }
    return size;
}

// Each count and each text fits its field: CheckCacheIndex passed.
void WriteEntry(ByteWriter& writer, const CacheEntry& entry) {
    WriteLongText(writer, entry.source);
    writer.Write(entry.sourceSize);
    writer.WriteBytes(entry.sourceHash.bytes);
    writer.Write(static_cast<std::uint8_t>(entry.outcome));
    writer.Write(static_cast<std::uint8_t>(entry.resultKind));
    WriteLongText(writer, entry.result);
    writer.Write(entry.resultSize);
    writer.Write(static_cast<std::uint16_t>(entry.counts.size()));
    for (const CacheCount& count : entry.counts) {
        WriteShortText(writer, count.name);
        writer.Write(count.value);
    }
    writer.Write(static_cast<std::uint16_t>(entry.messages.size()));
    for (const std::string& message : entry.messages) {
        WriteLongText(writer, message);
    }
}

} // namespace

core::Result<std::vector<std::byte>> WriteCacheIndex(const CacheIndex& index) {
    if (auto size = CheckCacheIndexSize(EncodedSize(index)); !size) {
        return tl::unexpected(size.error());
    }
    if (auto valid = CheckCacheIndex(index); !valid) {
        return tl::unexpected(valid.error());
    }
    ByteWriter writer;
    writer.WriteBytes(layout::kMark);
    writer.Write(kCacheIndexFormatVersion);
    writer.Write(std::uint16_t{0});
    writer.Write(index.conversionVersion);
    // Fewer than 2^32: the size of the file passed kLargestCacheIndex.
    writer.Write(static_cast<std::uint32_t>(index.entries.size()));
    for (const CacheEntry& entry : index.entries) {
        WriteEntry(writer, entry);
    }
    return writer.TakeBytes();
}

} // namespace nexum::assets
