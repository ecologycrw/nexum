#pragma once

// The files of a folder and of the folders inside it, as the system lists them, without following a link.
// Engine/AssetLoading lists once the folder that the virtual file system mounts. The listing waits for the
// disk, so it never runs inside the frame (INV-06).

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

#include "Nexum/Core/Result.hpp"

namespace nexum::platform {

struct FolderListing {
    // The path of each file, relative to the folder, in UTF-8 and with "/" between the folders, in the order
    // of the bytes. The folders themselves are not listed, so an empty folder leaves nothing.
    std::vector<std::string> files;
    // What the listing did not follow, in the same form and order: a symbolic link, to a file or to a folder;
    // on Windows, a junction; and anything that is neither a file nor a folder, such as a pipe.
    std::vector<std::string> notFollowed;
};

// Lists the files of the folder and of every folder inside it. A link inside is never followed, so nothing
// outside the folder is listed; the folder itself may be a link, which the caller chose. Every entry counts
// toward the limit, the folders inside too: the listing stops at the first entry beyond `limit`, so a folder
// from outside cannot ask for more memory than the caller allows (INV-12).
//
// On Windows, a name is UTF-16, and one that cannot be written in UTF-8 is refused. On Linux and on macOS, a
// name is a sequence of bytes, given as the system keeps it, even when it is not UTF-8: the caller checks the
// names.
//
// Refuses a folder that does not exist or is not a folder, and a folder that the system cannot list, with the
// reason of the system. A reason names a folder inside by its relative path, and the folder itself only as
// "it": the caller names it, so a tool can keep a folder of the developer out of its output.
[[nodiscard]] core::Result<FolderListing> ListFolderFiles(const std::filesystem::path& folder,
                                                          std::size_t limit);

} // namespace nexum::platform
