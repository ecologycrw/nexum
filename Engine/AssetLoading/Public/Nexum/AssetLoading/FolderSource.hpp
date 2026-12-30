#pragma once

// A folder as a source of the VFS (Nexum/Assets/Vfs.hpp). Its files are listed once, when it opens, by
// Engine/Platform, without following a link, so the VFS never reads outside the folder; a file made later
// appears only in a folder opened again. Listing the folder and reading a file wait for the disk, so they
// never run inside the frame (INV-06).

#include <cstddef>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Core/Result.hpp"

namespace nexum::asset_loading {

// The most entries that an opened folder may have, counting the folders inside and those of them. Each entry
// keeps its name, so a folder from outside cannot ask for more memory than this allows (INV-12): with names
// of about a hundred bytes, some 25 MB.
inline constexpr std::size_t kMostFolderEntries = 262'144;

class FolderSource final : public assets::VfsSource {
public:
    // Lists the files of the folder and of the folders inside it. Refuses, with the reason of
    // Engine/Platform, a folder that does not exist or is not a folder, one with more than `mostEntries`
    // entries and one that the system cannot list. The reasons name the folder itself only as "it": the
    // caller names it.
    [[nodiscard]] static core::Result<std::unique_ptr<FolderSource>>
    Open(const std::filesystem::path& folder, std::size_t mostEntries = kMostFolderEntries);

    // The path of each file, relative to the folder, in UTF-8 and with "/", in the order of the bytes.
    [[nodiscard]] std::span<const std::string> Files() const override;

    // Reads the file of the listing, never another path, with the limit of ReadFileBytes.
    [[nodiscard]] core::Result<std::vector<std::byte>> Read(std::size_t index,
                                                            std::size_t limit) const override;

    // What the listing did not follow: a link, and anything that is neither a file nor a folder. The VFS
    // never sees them; the caller may tell the developer about them.
    [[nodiscard]] std::span<const std::string> NotFollowed() const noexcept;

    // Use Open, not this.
    FolderSource(std::filesystem::path folder, std::vector<std::string> files,
                 std::vector<std::string> notFollowed) noexcept;

private:
    std::filesystem::path m_folder;
    std::vector<std::string> m_files;
    std::vector<std::string> m_notFollowed;
};

} // namespace nexum::asset_loading
