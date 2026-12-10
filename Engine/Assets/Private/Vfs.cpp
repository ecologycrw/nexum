#include "Nexum/Assets/Vfs.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "Nexum/Assets/CacheIndex.hpp"
#include "Text.hpp"

namespace nexum::assets {

namespace {

// The name with its ASCII letters made small. The other bytes stay as they are, so a name in UTF-8 keeps its
// letters outside ASCII.
[[nodiscard]] std::string Small(std::string_view name) {
    std::string small(name);
    for (char& unit : small) {
        if (unit >= 'A' && unit <= 'Z') {
            unit = static_cast<char>(unit - 'A' + 'a');
        }
    }
    return small;
}

// How a reason names a name: with its text when it is UTF-8 without control characters, so that what a reason
// shows never reaches a terminal as a control character.
[[nodiscard]] std::string Named(std::string_view name) {
    if (name.empty() || !CheckText(name, kLongestLongText, "the name")) {
        return "the name";
    }
    return "the name " + std::string(name);
}

} // namespace

Vfs::Vfs() = default;
Vfs::Vfs(Vfs&&) noexcept = default;
Vfs& Vfs::operator=(Vfs&&) noexcept = default;
Vfs::~Vfs() = default;

core::Result<void> Vfs::Mount(std::unique_ptr<VfsSource> source, std::int32_t priority) {
    if (source == nullptr) {
        return core::MakeError("the VFS got no source");
    }
    if (std::ranges::any_of(m_mounts,
                            [priority](const Mounted& mounted) { return mounted.priority == priority; })) {
        return core::MakeError("the priority " + std::to_string(priority) + " is already mounted");
    }
    // Every name is checked before anything is mounted, so a refused source leaves the VFS as it was.
    const std::span<const std::string> files = source->Files();
    std::unordered_map<std::string, std::size_t> names;
    names.reserve(files.size());
    for (std::size_t index = 0; index < files.size(); ++index) {
        const std::string& name = files[index];
        if (auto checked = CheckCachePath(name, Named(name)); !checked) {
            return checked;
        }
        const auto [place, added] = names.try_emplace(Small(name), index);
        if (!added) {
            return core::MakeError("the names " + files[place->second] + " and " + name +
                                   " are the same apart from the case of the ASCII letters");
        }
    }
    // The room comes first, so the names never point to a mount that is missing.
    m_mounts.reserve(m_mounts.size() + 1);
    m_files.reserve(m_files.size() + names.size());
    const std::size_t mount = m_mounts.size();
    for (const auto& [key, file] : names) {
        const auto [place, added] = m_files.try_emplace(key, Place{.mount = mount, .file = file});
        if (!added && m_mounts[place->second.mount].priority < priority) {
            place->second = Place{.mount = mount, .file = file};
        }
    }
    m_mounts.push_back(Mounted{.source = std::move(source), .priority = priority});
    return {};
}

core::Result<Vfs::Place> Vfs::Locate(std::string_view name) const {
    if (auto checked = CheckCachePath(name, Named(name)); !checked) {
        return tl::unexpected(checked.error());
    }
    const auto found = m_files.find(Small(name));
    if (found == m_files.end()) {
        return core::MakeError("the file " + std::string(name) + " does not exist");
    }
    return found->second;
}

core::Result<void> Vfs::Find(std::string_view name) const {
    const auto place = Locate(name);
    if (!place) {
        return tl::unexpected(place.error());
    }
    return {};
}

core::Result<std::vector<std::byte>> Vfs::Read(std::string_view name, std::size_t limit) const {
    const auto place = Locate(name);
    if (!place) {
        return tl::unexpected(place.error());
    }
    return m_mounts[place->mount].source->Read(place->file, limit);
}

} // namespace nexum::assets
