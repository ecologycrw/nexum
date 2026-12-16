#pragma once

#include <cstddef>
#include <filesystem>
#include <span>
#include <string_view>
#include <vector>

#include "Nexum/Core/Result.hpp"

namespace nexum::platform {

// Reads the whole content of a file, as it is on the disk. The size of the file is checked first: a file
// larger than limit bytes is refused before any of its content is read and before any memory is asked for it,
// so a file from outside cannot ask for more memory than the caller allows (INV-12). The reading waits for
// the disk, so it never runs inside the frame (INV-06).
[[nodiscard]] core::Result<std::vector<std::byte>> ReadFileBytes(const std::filesystem::path& path,
                                                                 std::size_t limit);

// Reads the first `count` bytes of a file, or the whole file when it is shorter, as they are on the disk.
// Only those bytes are read, and only their memory is asked for, so a tool can look at the header of a large
// file. The reading waits for the disk, so it never runs inside the frame (INV-06).
[[nodiscard]] core::Result<std::vector<std::byte>> ReadFileStart(const std::filesystem::path& path,
                                                                 std::size_t count);

// Writes the bytes as the whole content of a file, replacing the file if it exists. The answer comes after
// the file is closed, so a disk that fills up is an error too. A failure may leave the file cut. The writing
// waits for the disk, so it never runs inside the frame (INV-06).
[[nodiscard]] core::Result<void> WriteFileBytes(const std::filesystem::path& path,
                                                std::span<const std::byte> bytes);

// The ending of the name of the new file that ReplaceFileBytes writes next to a file.
inline constexpr std::string_view kNewFileEnding = ".new";

// Writes the bytes as the whole content of a file through a new file next to it, named as the file with
// kNewFileEnding at the end, which then takes the place of the file. So a program that stops in the middle
// leaves the file as it was or with all of the new bytes, never with part of them; a new file that it leaves
// is replaced at the next writing. The bytes are not forced to the disk before the new file takes the place,
// so a failure of the system or of the power may still leave the file cut: a reader checks what it reads.
// Returns an error with the reason when the new file cannot be written or cannot take the place of the file,
// which then stays as it was, without the new file next to it. The writing waits for the disk, so it never
// runs inside the frame (INV-06).
[[nodiscard]] core::Result<void> ReplaceFileBytes(const std::filesystem::path& path,
                                                  std::span<const std::byte> bytes);

} // namespace nexum::platform
