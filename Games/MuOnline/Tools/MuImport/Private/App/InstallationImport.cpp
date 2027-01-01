#include "MuImport/App/InstallationImport.hpp"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "MuImport/App/AudioFolders.hpp"
#include "MuImport/Convert/ConversionVersion.hpp"
#include "MuImport/Formats/Table/TableCheck.hpp"
#include "Nexum/Assets/CellField.hpp"
#include "Nexum/Assets/HeightField.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Assets/Origin.hpp"
#include "Nexum/Assets/Texture.hpp"
#include "Nexum/Assets/TileField.hpp"
#include "SourceFiles.hpp"

namespace muimport::app {

namespace core = nexum::core;
namespace fs = std::filesystem;

namespace {

using nexum::assets::CacheEntry;
using nexum::assets::CacheIndex;
using nexum::assets::CacheOutcome;
using nexum::assets::CacheResultKind;
using output::CacheFolder;

// The entry of one file after the import, whether it was kept from the previous index, and the check of a
// data table that was read.
struct ImportedFile {
    CacheEntry entry;
    bool kept = false;
    std::optional<formats::TableCheck> table;
};

// The entry of the previous index for this source path, if it has one. The entries of an index are in the
// order of the bytes of their source paths, as the strings compare them.
[[nodiscard]] const CacheEntry* PreviousEntry(const CacheIndex& previous, const std::string& source) {
    const auto found = std::ranges::lower_bound(previous.entries, source, {}, &CacheEntry::source);
    return found != previous.entries.end() && found->source == source ? &*found : nullptr;
}

// The start of a result of one kind that gives its origin, and the reading of the origin from it.
struct OriginReading {
    std::size_t headerSize = 0;
    core::Result<nexum::assets::Origin> (*parse)(std::span<const std::byte>) = nullptr;
};

// The reading of the origin of a result of `kind`, and nothing for an entry without a result.
[[nodiscard]] std::optional<OriginReading> OriginReadingOf(CacheResultKind kind) {
    switch (kind) {
    case CacheResultKind::Model:
        return OriginReading{.headerSize = nexum::assets::kModelHeaderSize,
                             .parse = &nexum::assets::ParseModelOrigin};
    case CacheResultKind::Texture:
        return OriginReading{.headerSize = nexum::assets::kTextureHeaderSize,
                             .parse = &nexum::assets::ParseTextureOrigin};
    case CacheResultKind::HeightField:
        return OriginReading{.headerSize = nexum::assets::kHeightFieldHeaderSize,
                             .parse = &nexum::assets::ParseHeightFieldOrigin};
    case CacheResultKind::CellField:
        return OriginReading{.headerSize = nexum::assets::kCellFieldHeaderSize,
                             .parse = &nexum::assets::ParseCellFieldOrigin};
    case CacheResultKind::TileField:
        return OriginReading{.headerSize = nexum::assets::kTileFieldHeaderSize,
                             .parse = &nexum::assets::ParseTileFieldOrigin};
    case CacheResultKind::None:
        break;
    }
    return std::nullopt;
}

// Whether the header of the result says that it came from this source and this conversion version. An import
// cut in the middle may have written over the result, with the same size, what another source or another
// version gave, and left the previous index in place.
[[nodiscard]] bool ResultCameFrom(const CacheEntry& previous, const CacheFolder& cache) {
    const std::optional<OriginReading> reading = OriginReadingOf(previous.resultKind);
    if (!reading) {
        return false;
    }
    const auto start = cache.ReadResultStart(previous.result, reading->headerSize);
    if (!start) {
        return false;
    }
    const auto origin = reading->parse(*start);
    return origin && *origin == nexum::assets::Origin{.conversionVersion = convert::kConversionVersion,
                                                      .source = previous.sourceHash};
}

// Whether the entry of the previous index can stay for the file that was read: the same size and SHA-256 and,
// for a converted file, the same result, still in the cache with its size and with this source and this
// conversion version in its header.
[[nodiscard]] bool CanKeep(const CacheEntry& previous, const CacheEntry& read, const OpenedFile& opened,
                           const CacheFolder& cache) {
    if (previous.sourceSize != read.sourceSize || previous.sourceHash != read.sourceHash) {
        return false;
    }
    if (previous.outcome != CacheOutcome::Converted) {
        return true;
    }
    return previous.result == opened.cacheName && cache.HasResult(previous.result, previous.resultSize) &&
           ResultCameFrom(previous, cache);
}

// Reads one file and keeps its previous entry or converts it, writing its result in the cache. A data table
// is checked also when its entry is kept, because the index keeps only a part of its check.
[[nodiscard]] core::Result<ImportedFile> ImportFile(const fs::path& folder, const OpenedFile& opened,
                                                    const CacheIndex* previous, const CacheFolder& cache) {
    SourceRead read = ReadOpenedFile(folder, opened);
    if (!read.bytes) {
        return ImportedFile{.entry = std::move(read.entry), .kept = false, .table = std::nullopt};
    }
    std::optional<formats::TableCheck> table = CheckSourceTable(opened, *read.bytes);
    if (previous != nullptr) {
        const CacheEntry* before = PreviousEntry(*previous, read.entry.source);
        if (before != nullptr && CanKeep(*before, read.entry, opened, cache)) {
            return ImportedFile{.entry = *before, .kept = true, .table = std::move(table)};
        }
    }
    const convert::ConvertedFile converted = ConvertSource(opened, *read.bytes, table, read.entry);
    if (converted.outcome == CacheOutcome::Converted) {
        if (auto written = cache.WriteResult(read.entry.result, converted.result); !written) {
            return tl::unexpected(written.error());
        }
    }
    return ImportedFile{.entry = std::move(read.entry), .kept = false, .table = std::move(table)};
}

// Removes the results of the previous index that the new entries do not have, and gives them.
[[nodiscard]] core::Result<std::vector<std::string>> RemoveOldResults(const CacheIndex& previous,
                                                                      const std::vector<CacheEntry>& entries,
                                                                      const CacheFolder& cache) {
    std::set<std::string_view> results;
    for (const CacheEntry& entry : entries) {
        if (entry.outcome == CacheOutcome::Converted) {
            results.insert(entry.result);
        }
    }
    std::vector<std::string> removed;
    for (const CacheEntry& before : previous.entries) {
        if (before.outcome != CacheOutcome::Converted || results.contains(before.result)) {
            continue;
        }
        if (auto done = cache.RemoveResult(before.result); !done) {
            return tl::unexpected(done.error());
        }
        removed.push_back(before.result);
    }
    return removed;
}

} // namespace

core::Result<InstallationImport>
ImportInstallation(const fs::path& folder, const InstallationListing& listing, const CacheFolder& cache) {
    const auto read = cache.ReadIndex();
    if (!read) {
        return tl::unexpected(read.error());
    }
    const std::optional<CacheIndex>& previous = *read;
    // Only an index of the same conversion version keeps entries: with another, everything is converted
    // again.
    const CacheIndex* same = nullptr;
    if (previous.has_value() && previous->conversionVersion == convert::kConversionVersion) {
        same = &*previous;
    }

    SortedFiles sorted = SortFiles(listing);
    InstallationImport imported;
    InstallationCheck& check = imported.check;
    check.notOpened = std::move(sorted.notOpened);
    check.notFollowed = listing.notFollowed;
    // One file at a time: its bytes and its result are gone before the next is read.
    for (const OpenedFile& opened : sorted.opened) {
        auto file = ImportFile(folder, opened, same, cache);
        if (!file) {
            return tl::unexpected(file.error());
        }
        if (file->kept) {
            imported.kept.push_back(check.entries.size());
        }
        if (file->table) {
            check.tables.push_back(
                CheckedTable{.entry = check.entries.size(), .check = std::move(*file->table)});
        }
        check.cacheSize += file->entry.resultSize;
        check.entries.push_back(std::move(file->entry));
    }
    check.audioFolders = AudioFoldersOf(check.entries);

    if (previous.has_value()) {
        auto removed = RemoveOldResults(*previous, check.entries, cache);
        if (!removed) {
            return tl::unexpected(removed.error());
        }
        imported.removed = std::move(*removed);
    }
    const auto index = nexum::assets::WriteCacheIndex(IndexOf(check.entries));
    if (!index) {
        return core::MakeError("the index of the cache cannot be written: " + index.error().message);
    }
    if (auto written = cache.WriteIndex(*index); !written) {
        return tl::unexpected(written.error());
    }
    check.cacheSize += index->size();
    return imported;
}

} // namespace muimport::app
