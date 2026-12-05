#pragma once

// What the system says about a path, without opening it: its kind, its size and the time of its last change.
// The importer of a game compares them for every file of an installation at the start and at the end of a
// command, to prove that the installation did not change, and uses the size of a result in its cache to know
// whether the result can be kept. Asking waits for the disk, so it never runs inside the frame (INV-06).

#include <cstdint>
#include <filesystem>

#include "Nexum/Core/Result.hpp"

namespace nexum::platform {

enum class PathKind : std::uint8_t {
    File,
    Folder,
    // Anything else, such as a device or a pipe.
    Other,
};

struct PathStatus {
    PathKind kind = PathKind::Other;
    // The size of a file, in bytes; 0 for anything else.
    std::uint64_t size = 0;
    // The time of the last change of the content, in nanoseconds since 1970-01-01 UTC, with the precision
    // that the system keeps: on Windows, 100 nanoseconds.
    std::int64_t lastChange = 0;

    friend bool operator==(const PathStatus&, const PathStatus&) = default;
};

// The status of the path. A symbolic link is not the same on every system: on Linux and on macOS, SDL
// follows it and gives the status of what it points to; on Windows, it gives the status of the link itself.
// So a caller that must know whether the path is a link asks std::filesystem::symlink_status first, as the
// importer does. Refuses, with the reason of the system, a path that does not exist and one that the system
// cannot read. The reason never names the path: the caller names it, so a tool can keep a folder of the
// developer out of its output.
[[nodiscard]] core::Result<PathStatus> ReadPathStatus(const std::filesystem::path& path);

} // namespace nexum::platform
