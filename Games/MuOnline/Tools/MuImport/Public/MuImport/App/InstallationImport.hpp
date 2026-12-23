#pragma once

// The import of an installation (CA-11 of slice 3): the same reading, checks and conversion as the check, one
// file at a time, with each result written in the cache, and the index written last.
//
// What did not change is kept. A file keeps its entry of the previous index when the index has the same
// conversion version and the file has the same path, size and SHA-256; when the file was converted, its
// result has to be in the cache too, with the same path and size. Then the file is not converted, and its
// result is not written again. The results of the previous index that the new one does not have are removed
// from the cache, and only they: a file of the cache that no index names is never touched. A data table is
// checked again also when its entry is kept, because the report shows the whole check of its bytes, and the
// index keeps only a part of it (InstallationCheck::tables).

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

#include "MuImport/App/Installation.hpp"
#include "MuImport/App/InstallationCheck.hpp"
#include "MuImport/Output/CacheFolder.hpp"
#include "Nexum/Core/Result.hpp"

namespace muimport::app {

struct InstallationImport {
    // What the import found, as the check gives it. The size of the cache is the one of the results and of
    // the index that it has after the import.
    InstallationCheck check;
    // The positions, in check.entries, of the files that kept their entries of the previous index.
    std::vector<std::size_t> kept;
    // The results of the previous index that the new one does not have, removed from the cache, in the order
    // of the previous index.
    std::vector<std::string> removed;
};

// Imports each file of `listing`, which ListInstallation gave for `folder`, into `cache`, which has been
// created. Refuses, with the reason, and ends there: a previous index that cannot be read or is not valid,
// before anything is written or removed; a result that cannot be written or removed (CacheFolder); and an
// index that cannot be written. The new index is then not written, and the previous one stays: the next
// import redoes what changed.
[[nodiscard]] nexum::core::Result<InstallationImport> ImportInstallation(const std::filesystem::path& folder,
                                                                         const InstallationListing& listing,
                                                                         const output::CacheFolder& cache);

} // namespace muimport::app
