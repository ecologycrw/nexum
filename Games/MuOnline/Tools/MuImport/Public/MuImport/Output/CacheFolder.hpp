#pragma once

// The folder of the cache, as the import writes it (CA-11 and CA-12 of slice 3) and the export reads it
// (CA-13): the results, the index and the report, always inside the folder, and never in the installation.
// Every path of a result is relative to the folder of the cache, in UTF-8, with "/" between its parts, and
// nexum::assets::CheckCachePath accepted it.
//
// The folder is resolved with its links when it is checked or opened, and again when it is created. Before a
// result is read, written or removed, the folder it is in is resolved too, with the links that exist on the
// way: a result whose folder is not inside the folder of the cache after that is refused. The result itself
// is never followed: a link in its place is removed, and not what it points to, and is never read. So a link
// inside the cache never makes the importer read, write or remove anything outside it.

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Core/Result.hpp"

namespace muimport::output {

// The name of the index in the folder of the cache, which the game reads too.
inline constexpr std::string_view kCacheIndexName = nexum::assets::kCacheIndexName;
// The file that the index is written to before it takes the place of the index.
inline constexpr std::string_view kNewCacheIndexName = "cache.nxindex.new";
// The whole report of the import (CA-12 of slice 3).
inline constexpr std::string_view kImportReportName = "import-report.txt";

class CacheFolder {
public:
    // Refuses, with the reason, a cache that is the folder of the installation, is inside it or holds it,
    // after the links of both are resolved, and a cache that exists and is not a folder. In this comparison,
    // an ASCII letter and its capital count as the same on every system, so a cache that might be inside the
    // installation on a system that ignores the case is refused. Creates nothing.
    [[nodiscard]] static nexum::core::Result<CacheFolder> Check(const std::filesystem::path& installation,
                                                                const std::filesystem::path& cache);

    // The folder of a cache that the import already wrote, for the export, which only reads it. Refuses, with
    // the reason, a cache that does not exist or is not a folder.
    [[nodiscard]] static nexum::core::Result<CacheFolder> Open(const std::filesystem::path& cache);

    // Creates the folder, with the folders above it that are missing, and resolves it again.
    [[nodiscard]] nexum::core::Result<void> Create();

    // Refuses, with the reason, a file of the export that would be inside the cache, which only the import
    // writes, after the links of its folder are resolved. As in Check, an ASCII letter and its capital count
    // as the same.
    [[nodiscard]] nexum::core::Result<void> CheckOutside(const std::filesystem::path& file) const;

    // The whole content of the result, or nothing when it does not exist. Refuses, with the reason, a result
    // that is not inside the cache, that is a folder or a link, that is larger than `largest` bytes, checked
    // before any of it is read, and a reading that fails.
    [[nodiscard]] nexum::core::Result<std::optional<std::vector<std::byte>>>
    ReadResult(std::string_view result, std::size_t largest) const;

    // The index that the previous import wrote, or nothing when there is none. Refuses, with the reason, an
    // index that is a folder or a link, which is not followed, that cannot be read or that is not valid
    // (nexum::assets::ParseCacheIndex). The reason of an index that is not a file or not valid ends with what
    // the dev does: start the cache again.
    [[nodiscard]] nexum::core::Result<std::optional<nexum::assets::CacheIndex>> ReadIndex() const;

    // Whether the result is a file inside the cache, and not a link, with this size.
    [[nodiscard]] bool HasResult(std::string_view result, std::uint64_t size) const;

    // The first `count` bytes of the result, or all of it when it is shorter. Refuses, with the reason, a
    // result that is not inside the cache, that does not exist, that is a folder or a link, and a reading
    // that fails.
    [[nodiscard]] nexum::core::Result<std::vector<std::byte>> ReadResultStart(std::string_view result,
                                                                              std::size_t count) const;

    // Writes the bytes as the whole result, with the folders it needs. A file or a link that is already in
    // its place is removed first, so nothing is written through a link or through another name of a file
    // somewhere else. Refuses, with the reason, a result that is not inside the cache or is a folder, and a
    // writing that fails.
    [[nodiscard]] nexum::core::Result<void> WriteResult(std::string_view result,
                                                        std::span<const std::byte> bytes) const;

    // Removes the result. Nothing happens when it does not exist. Refuses, with the reason, a result that is
    // not inside the cache or is a folder, and a removal that fails.
    [[nodiscard]] nexum::core::Result<void> RemoveResult(std::string_view result) const;

    // Writes the bytes of the index, last: first to kNewCacheIndexName, which then takes the place of the
    // index. So an import cut in the middle leaves the previous index whole, and the next one redoes what
    // changed.
    [[nodiscard]] nexum::core::Result<void> WriteIndex(std::span<const std::byte> bytes) const;

    // Writes the text as the whole report of the import (kImportReportName), after the index. A file or a
    // link that is already in its place is removed first, as for a result. Refuses, with the reason, a report
    // that is a folder, and a writing that fails.
    [[nodiscard]] nexum::core::Result<void> WriteReport(std::string_view text) const;

private:
    explicit CacheFolder(std::filesystem::path folder) : m_folder(std::move(folder)) {}

    // The path of the result in the cache: its folder resolved with its links, which must be the folder of
    // the cache or be inside it, and its own name, which is not followed. The reason why it is refused
    // otherwise.
    [[nodiscard]] nexum::core::Result<std::filesystem::path> PathOf(std::string_view result) const;

    // The folder of the cache, with its links resolved.
    std::filesystem::path m_folder;
};

} // namespace muimport::output
