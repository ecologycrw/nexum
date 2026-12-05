#pragma once

// The installation of the game, as the importer sees it (the plan of slice 3, item 10, and CA-11): the list
// of its files and the reading of one of them. The importer never writes in it.
//
// The output of the importer never shows the folder of the installation (the plan of slice 3, item 12): every
// path here is relative to the folder, and no reason names the folder or a file in it. The caller names the
// file, with its path in the installation. The reasons of the system are written with each byte outside
// printable ASCII as %XX, so the index of the cache can keep them.

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "Nexum/Core/Result.hpp"

namespace muimport::app {

// The largest file of the installation that the importer reads: 128 MiB.
inline constexpr std::uint64_t kLargestSourceFile = std::uint64_t{128} * 1024 * 1024;

// A file of the installation. The listing gives only its path: the size of a file that the importer opens
// comes from its reading.
struct InstallationFile {
    // The path relative to the folder of the installation, in UTF-8, with "/" between its parts.
    std::string path;

    friend bool operator==(const InstallationFile&, const InstallationFile&) = default;
};

struct InstallationListing {
    // Every file, in the order of the bytes of their paths.
    std::vector<InstallationFile> files;
    // The links, to folders or to files, and the other entries that are neither a folder nor a file, in the
    // order of the bytes of their paths. The importer does not follow them, so it never reads outside the
    // folder of the installation.
    std::vector<std::string> notFollowed;

    friend bool operator==(const InstallationListing&, const InstallationListing&) = default;
};

// Refuses, with the reason, a path that does not exist, one whose kind the system cannot give, and one that
// is not a folder. The folder itself may be a link: the developer chose it.
[[nodiscard]] nexum::core::Result<void> CheckInstallationFolder(const std::filesystem::path& folder);

// Lists the folder of an installation and every folder inside it, without following a link. Refuses, with the
// reason, what CheckInstallationFolder refuses, a folder inside that the system cannot list and a name that
// cannot be written in UTF-8.
[[nodiscard]] nexum::core::Result<InstallationListing> ListInstallation(const std::filesystem::path& folder);

// The path of a file of the installation `folder`, from its path relative to it, in UTF-8, with "/" between
// its parts, as the listing gives it.
[[nodiscard]] std::filesystem::path InstallationPath(const std::filesystem::path& folder,
                                                     std::string_view relative);

// Reads a whole file. Its size is checked first, at the end of the open file: a file larger than `limit`
// bytes is refused before its content is read and before any memory is asked for it. Refuses too a file that
// cannot be opened and one whose size changes while it is read. The bytes come as the standard streams give
// them; std::as_bytes turns them into bytes.
[[nodiscard]] nexum::core::Result<std::vector<char>> ReadSourceFile(const std::filesystem::path& file,
                                                                    std::uint64_t limit);

} // namespace muimport::app
