#pragma once

// The index of the cache (cache.nxindex), version 1 (ADR 0044 and the plan of slice 3, "O índice
// (cache.nxindex), versão 1"; the outcome "checked" and the result "height field" came with the plan of
// slice 7, "Os valores novos do índice do cache", the result "cell field" with ADR 0054, and the result "tile
// field" with ADR 0058, without changing the layout): what each source file of an import became, so the next
// import redoes only what changed and its report stays whole when a file is not redone. An index has a single
// way to be written, so reading a valid file and writing it again gives the same bytes. The reading checks
// the whole index before giving it and refuses each invalid case with the exact reason (INV-12).
//
// The layout, all in little-endian. A short text is a byte with its size, from 0 to 255, and then the bytes;
// a long text is 2 bytes with its size, from 0 to 4,096, and then the bytes. Both are UTF-8 without control
// characters, and the reserved field is 0.
// - The header, 20 bytes: the mark "NXCACHE" and the byte 1A; the format version (2); a reserved field (2);
//   the conversion version (4); and the entry count (4).
// - Each entry: the source path (long text), the size of the source (8) and its SHA-256 (32); the outcome
//   (1); the kind of the result (1), its path (long text) and its size (8); the number of counts (2) and, for
//   each count, its name (short text) and its value (8); and the number of messages (2) and each message
//   (long text).

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace nexum::assets {

// The name of the index, at the top of the folder of the cache.
inline constexpr std::string_view kCacheIndexName = "cache.nxindex";

// The version of the format that this Nexum writes and reads. It grows when the layout of the file changes.
inline constexpr std::uint16_t kCacheIndexFormatVersion = 1;
// The largest index that is read, and so the largest that is written: 64 MiB.
inline constexpr std::size_t kLargestCacheIndex = std::size_t{64} * 1024 * 1024;

// What an import made of a source file.
enum class CacheOutcome : std::uint8_t {
    // The source became a result in the cache.
    Converted = 1,
    // The source does not have the content that its name says.
    OtherContent = 2,
    // A rule refused the source. A game may keep it for what its original refuses too.
    Refused = 3,
    // The source could not be converted.
    Failed = 4,
    // The source was read and checked, and only its entry is in the cache.
    Checked = 5,
};

enum class CacheResultKind : std::uint8_t {
    None = 0,
    Model = 1,
    Texture = 2,
    HeightField = 3,
    CellField = 4,
    TileField = 5,
};

// A number that the conversion of a source counted, for the report.
struct CacheCount {
    std::string name;
    std::uint64_t value = 0;

    friend bool operator==(const CacheCount&, const CacheCount&) = default;
};

struct CacheEntry {
    // The path of the source, relative to the installation (CheckCachePath).
    std::string source;
    std::uint64_t sourceSize = 0;
    core::Sha256Digest sourceHash;
    CacheOutcome outcome = CacheOutcome::Failed;
    // Only a converted entry has a result, and it always has one.
    CacheResultKind resultKind = CacheResultKind::None;
    // The path of the result, relative to the cache (CheckCachePath). Without a result, it is empty and its
    // size is 0.
    std::string result;
    std::uint64_t resultSize = 0;
    // In the order of the bytes of their names, each name once.
    std::vector<CacheCount> counts;
    // The warnings and the reasons of the conversion, in the order they came.
    std::vector<std::string> messages;

    friend bool operator==(const CacheEntry&, const CacheEntry&) = default;
};

struct CacheIndex {
    // Grows when the same source starts to give another result: an import with another version redoes all.
    std::uint32_t conversionVersion = 0;
    // In the order of the bytes of their source paths, each source once. No two results have the same path.
    std::vector<CacheEntry> entries;

    friend bool operator==(const CacheIndex&, const CacheIndex&) = default;
};

// A path of the index: a long text that is relative, with "/" between its parts. Refuses, with the reason, an
// empty path and a path with "\", ":" or a part that is empty, "." or "..", so a path never leaves the folder
// it is relative to. `what` names the path in the reason ("the result path of entry 2"). The tools check the
// names of the cache with it before they write anything.
[[nodiscard]] core::Result<void> CheckCachePath(std::string_view path, std::string_view what);

// The bytes of the file. Refuses, with the reason, an index whose file would be larger than
// kLargestCacheIndex, checked first, as the reading does; and then an index that breaks a rule of the format:
// a path refused by CheckCachePath, an outcome or a kind of result that is unknown, a result in an entry that
// is not converted or none in one that is, the entries or the counts out of the order of the bytes or
// repeated, two results with the same path, a text that is too long, is not UTF-8 or has a control character,
// and a number of counts or of messages larger than its field.
[[nodiscard]] core::Result<std::vector<std::byte>> WriteCacheIndex(const CacheIndex& index);

// Checks the whole file, in this order: its size against kLargestCacheIndex; the mark, the version and the
// reserved field; each entry, with each count against the bytes that are left before any memory is asked for
// it; the bytes left over at the end; and then the rules of WriteCacheIndex. Gives the first reason it found.
[[nodiscard]] core::Result<CacheIndex> ParseCacheIndex(std::span<const std::byte> bytes);

} // namespace nexum::assets
