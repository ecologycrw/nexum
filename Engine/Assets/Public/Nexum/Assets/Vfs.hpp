#pragma once

// The virtual file system (IV.4 of the reference spec). The game asks for a file by its name, relative and
// with "/" between the folders (CheckCachePath), and never knows where it comes from: each mount is a source
// with a priority. Today the only source is a folder, which Engine/AssetLoading opens
// (Nexum/AssetLoading/FolderSource.hpp); the package of the game of P-0030 becomes another source, with the
// same interface, without changing who reads. The destination mounts the mods over the converted cache, and
// the cache over the content of the game's own (D-08); the viewer mounts only the cache.
//
// Mount runs before the reading starts. Afterwards, Find and Read only read what the mounts keep, so they run
// on any thread at the same time, as the loading on the workers does, while no Mount runs. Reading a file
// waits for the disk, so it never runs inside the frame (INV-06).

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "Nexum/Core/Result.hpp"

namespace nexum::assets {

// A source of files that the VFS mounts. Its files are known when it is made, and never change after.
class VfsSource {
public:
    VfsSource() = default;
    VfsSource(const VfsSource&) = delete;
    VfsSource& operator=(const VfsSource&) = delete;
    VfsSource(VfsSource&&) = delete;
    VfsSource& operator=(VfsSource&&) = delete;
    virtual ~VfsSource() = default;

    // The name of each file, as the source keeps it. The VFS checks each one when it mounts the source.
    [[nodiscard]] virtual std::span<const std::string> Files() const = 0;

    // The whole content of the file at `index` of Files(). A file larger than `limit` bytes is refused before
    // its content is read. Runs on any thread, at the same time as other reads.
    [[nodiscard]] virtual core::Result<std::vector<std::byte>> Read(std::size_t index,
                                                                    std::size_t limit) const = 0;
};

class Vfs {
public:
    Vfs();
    Vfs(const Vfs&) = delete;
    Vfs& operator=(const Vfs&) = delete;
    Vfs(Vfs&&) noexcept;
    Vfs& operator=(Vfs&&) noexcept;
    ~Vfs();

    // Mounts the source. Of two mounts that have a file of the same name, the one with the larger priority
    // wins, whatever the order of the mounts. Refuses, with the reason and without mounting anything: a
    // priority that is already mounted, so a name never has two winners; a name of the source that
    // CheckCachePath refuses; and two names of the source that are the same apart from the case of the ASCII
    // letters, with both names.
    [[nodiscard]] core::Result<void> Mount(std::unique_ptr<VfsSource> source, std::int32_t priority);

    // Checks that a mount has the file, with the refusals of Read, without reading anything.
    [[nodiscard]] core::Result<void> Find(std::string_view name) const;

    // The whole content of the file `name`, from the mount with the largest priority that has it. The name is
    // found without telling apart the capital and the small ASCII letters; the other bytes must be the same.
    // Refuses, before any reading: a name that CheckCachePath refuses (empty, with "\" or ":", or with a part
    // that is empty, "." or ".."), and a name that no mount has, with the name. A file larger than `limit`
    // bytes is refused before its content is read.
    [[nodiscard]] core::Result<std::vector<std::byte>> Read(std::string_view name, std::size_t limit) const;

private:
    struct Mounted {
        std::unique_ptr<VfsSource> source;
        std::int32_t priority = 0;
    };

    // Where the winner of a name is: the mount and the index of the file in its source.
    struct Place {
        std::size_t mount = 0;
        std::size_t file = 0;
    };

    [[nodiscard]] core::Result<Place> Locate(std::string_view name) const;

    std::vector<Mounted> m_mounts;
    // Each name with its ASCII letters made small, and where its winner is.
    std::unordered_map<std::string, Place> m_files;
};

} // namespace nexum::assets
