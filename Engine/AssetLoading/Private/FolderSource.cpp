#include "Nexum/AssetLoading/FolderSource.hpp"

#include <cstddef>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "Nexum/Platform/FileBytes.hpp"
#include "Nexum/Platform/FolderListing.hpp"

namespace nexum::asset_loading {

core::Result<std::unique_ptr<FolderSource>> FolderSource::Open(const std::filesystem::path& folder,
                                                               std::size_t mostEntries) {
    auto listing = platform::ListFolderFiles(folder, mostEntries);
    if (!listing) {
        return tl::unexpected(listing.error());
    }
    return std::make_unique<FolderSource>(folder, std::move(listing->files), std::move(listing->notFollowed));
}

FolderSource::FolderSource(std::filesystem::path folder, std::vector<std::string> files,
                           std::vector<std::string> notFollowed) noexcept
    : m_folder(std::move(folder)), m_files(std::move(files)), m_notFollowed(std::move(notFollowed)) {}

std::span<const std::string> FolderSource::Files() const {
    return m_files;
}

core::Result<std::vector<std::byte>> FolderSource::Read(std::size_t index, std::size_t limit) const {
    if (index >= m_files.size()) {
        return core::MakeError("the folder has no file " + std::to_string(index) + ", only " +
                               std::to_string(m_files.size()));
    }
    // The name came from the listing, in UTF-8, so the path is always one of the files listed inside the
    // folder.
    std::u8string name;
    for (const char unit : m_files[index]) {
        name.push_back(static_cast<char8_t>(unit));
    }
    return platform::ReadFileBytes(m_folder / std::filesystem::path(name), limit);
}

std::span<const std::string> FolderSource::NotFollowed() const noexcept {
    return m_notFollowed;
}

} // namespace nexum::asset_loading
