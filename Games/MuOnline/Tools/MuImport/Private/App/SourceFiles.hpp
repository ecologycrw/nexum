#pragma once

// The steps that the check and the import share for the files of an installation (CA-11 of slice 3): which
// files are opened, with the names of their results in the cache; the reading of one file, with its SHA-256;
// its conversion; and the index of the entries. The check keeps only the entries, and the import writes the
// results and the index too.

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "MuImport/App/Installation.hpp"
#include "MuImport/Convert/FileConversion.hpp"
#include "MuImport/Formats/Table/TableCheck.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Core/Result.hpp"

namespace muimport::app {

// A file of the installation that the importer opens, with the name of its result in the cache.
struct OpenedFile {
    const InstallationFile* file = nullptr;
    convert::SourceKind kind = convert::SourceKind::Model;
    // Empty for a kind that never has a result (CacheNameOf).
    std::string cacheName;
    // When other files would give the same name in the cache: the reason of its failure, with their paths.
    std::optional<std::string> sameName;
};

struct SortedFiles {
    // In the order of the listing.
    std::vector<OpenedFile> opened;
    // How many files of each other extension are not opened (InstallationCheck::notOpened).
    std::map<std::string, std::uint64_t> notOpened;
};

// Splits the files of the listing into the ones that the importer opens and the others, counted by extension.
// The opened files point into `listing`, which has to outlive them.
[[nodiscard]] SortedFiles SortFiles(const InstallationListing& listing);

// A file after its reading.
struct SourceRead {
    // The path and, when the file was read, its size and its SHA-256. A file that was not read has failed,
    // with the reason: its path cannot be kept by the index, another file gives its name in the cache, it is
    // larger than kLargestSourceFile, or it cannot be read. Then it keeps the size 0 and a SHA-256 of zeros.
    nexum::assets::CacheEntry entry;
    // The bytes of the file, when it was read.
    std::optional<std::vector<char>> bytes;
};

// Reads one file of the installation `folder`.
[[nodiscard]] SourceRead ReadOpenedFile(const std::filesystem::path& folder, const OpenedFile& opened);

// The check of the bytes of a data table that was read against the profile that its path gives
// (formats::CheckTable); nothing for a file of another kind.
[[nodiscard]] std::optional<formats::TableCheck> CheckSourceTable(const OpenedFile& opened,
                                                                  std::span<const char> bytes);

// Converts the bytes of a file that was read or, for a data table, takes `table`, the check that
// CheckSourceTable gave for them (convert::CheckedTableFile), and keeps in its entry what the index keeps:
// the outcome, the messages, the counts and, for a converted file, the kind, the path and the size of the
// result. Gives the result, with its messages and counts already moved to the entry.
[[nodiscard]] convert::ConvertedFile ConvertSource(const OpenedFile& opened, std::span<const char> bytes,
                                                   const std::optional<formats::TableCheck>& table,
                                                   nexum::assets::CacheEntry& entry);

// The index of the entries whose source paths the index can keep (nexum::assets::CheckCachePath), with the
// conversion version of this importer. A file whose path it cannot keep has failed, and stays out of it.
[[nodiscard]] nexum::assets::CacheIndex IndexOf(const std::vector<nexum::assets::CacheEntry>& entries);

} // namespace muimport::app
