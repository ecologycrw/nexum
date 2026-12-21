#include "MuImport/App/InstallationCheck.hpp"

#include <filesystem>
#include <optional>
#include <utility>

#include "MuImport/App/AudioFolders.hpp"
#include "MuImport/Formats/Table/TableCheck.hpp"
#include "SourceFiles.hpp"

namespace muimport::app {

namespace core = nexum::core;
namespace fs = std::filesystem;

core::Result<InstallationCheck> CheckInstallation(const fs::path& folder,
                                                  const InstallationListing& listing) {
    SortedFiles sorted = SortFiles(listing);
    InstallationCheck check;
    check.notOpened = std::move(sorted.notOpened);
    check.notFollowed = listing.notFollowed;

    // One file at a time: its bytes and its result are gone before the next is read.
    for (const OpenedFile& opened : sorted.opened) {
        SourceRead read = ReadOpenedFile(folder, opened);
        if (read.bytes) {
            std::optional<formats::TableCheck> table = CheckSourceTable(opened, *read.bytes);
            static_cast<void>(ConvertSource(opened, *read.bytes, table, read.entry));
            if (table) {
                check.tables.push_back(
                    CheckedTable{.entry = check.entries.size(), .check = std::move(*table)});
            }
        }
        check.cacheSize += read.entry.resultSize;
        check.entries.push_back(std::move(read.entry));
    }

    check.audioFolders = AudioFoldersOf(check.entries);

    const auto index = nexum::assets::WriteCacheIndex(IndexOf(check.entries));
    if (!index) {
        return core::MakeError("the index of the cache cannot be written: " + index.error().message);
    }
    check.cacheSize += index->size();
    return check;
}

} // namespace muimport::app
