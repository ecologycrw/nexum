#pragma once

// The check of an installation (CA-11 of slice 3): each file that the importer opens is read, checked and
// converted as the import does, one at a time, and nothing is written. What the check finds is what the index
// of the cache would keep, and the size of the cache it would write.

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "MuImport/App/Installation.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Core/Result.hpp"

namespace muimport::app {

struct InstallationCheck {
    // One entry for each file that the importer opens, in the order of the listing, as the index of the cache
    // would keep it: the outcome, the path and the size of the result, and the messages. A file that is not
    // read keeps the size 0 and a SHA-256 of zeros.
    std::vector<nexum::assets::CacheEntry> entries;
    // How many files of each other extension the importer did not open: the extension in small letters,
    // without the dot (ExtensionOf), empty for a file without one.
    std::map<std::string, std::uint64_t> notOpened;
    // The entries of the listing that the importer did not follow.
    std::vector<std::string> notFollowed;
    // The bytes that the cache would have: the models, the textures, the height grids and the index.
    std::uint64_t cacheSize = 0;
};

// Checks each file of `listing`, which ListInstallation gave for `folder`, in its order, without writing
// anything. A file fails, with the reason after its warnings, when: its path cannot be kept by the index
// (nexum::assets::CheckCachePath), and then it stays out of the index; another file would give its name in
// the cache, and then it is not read; it is larger than kLargestSourceFile, or cannot be read; or its
// conversion fails (FileConversion.hpp). Refuses, with the reason, only an index that cannot be written,
// which ends the check.
[[nodiscard]] nexum::core::Result<InstallationCheck> CheckInstallation(const std::filesystem::path& folder,
                                                                       const InstallationListing& listing);

} // namespace muimport::app
