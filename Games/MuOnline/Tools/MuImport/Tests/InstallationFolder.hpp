#pragma once

// The installations of the tests of the commands: folders of their own inside the build folder, where CTest
// runs the tests, with files of content of the Nexum's own. No file of the game is ever used.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "Nexum/Platform/FileBytes.hpp"
#include "Nexum/TestSupport/Utf8Path.hpp"

namespace muimport::tests {

// A folder of its own, emptied at the start of each test.
[[nodiscard]] inline std::filesystem::path FreshFolder(std::string_view name) {
    const std::filesystem::path folder = std::filesystem::current_path() / "muimport_test_output" / name;
    std::error_code ignored;
    std::filesystem::remove_all(folder, ignored);
    std::filesystem::create_directories(folder);
    return folder;
}

// A relative path from its text in UTF-8, with "/" between its parts.
[[nodiscard]] inline std::filesystem::path Utf8Path(std::string_view text) {
    std::u8string units;
    for (const char unit : text) {
        units.push_back(static_cast<char8_t>(unit));
    }
    return {units};
}

// Writes a file of an installation, with the folders it needs.
inline void WriteInstallationFile(const std::filesystem::path& folder, std::string_view relative,
                                  std::span<const std::byte> bytes) {
    const std::filesystem::path file = folder / Utf8Path(relative);
    std::filesystem::create_directories(file.parent_path());
    const auto written = nexum::platform::WriteFileBytes(file, bytes);
    REQUIRE_MESSAGE(written.has_value(), (written ? std::string{} : written.error().message));
}

// The whole content of a file, which a test compares.
[[nodiscard]] inline std::vector<std::byte> FileContent(const std::filesystem::path& file) {
    auto bytes = nexum::platform::ReadFileBytes(file, std::size_t{64} * 1024 * 1024);
    REQUIRE_MESSAGE(bytes.has_value(), (bytes ? std::string{} : bytes.error().message));
    return std::move(*bytes);
}

// Makes `link` a link to the folder `target`: on Windows, a junction, which any account can create with the
// command of the system, because the standard library cannot; elsewhere, a symbolic link.
inline void LinkFolder(const std::filesystem::path& link, const std::filesystem::path& target) {
#ifdef _WIN32
    const std::string command = "mklink /J \"" + link.string() + "\" \"" + target.string() + "\" >NUL";
    REQUIRE(std::system(command.c_str()) == 0);
#else
    std::filesystem::create_directory_symlink(target, link);
#endif
    REQUIRE(std::filesystem::exists(link));
}

// Every entry under a folder, with its kind and, for a file, its size and the time of its last change, in the
// order of the paths: what a test compares to prove that nothing was written, changed or removed there. The
// time of a folder does not count: on Windows, the one that its parent keeps is updated late after a file is
// written in it, and the entries show any file added or removed. The file itself gives its size and time.
struct FolderEntry {
    std::string path;
    std::filesystem::file_type type = std::filesystem::file_type::none;
    std::uintmax_t size = 0;
    std::filesystem::file_time_type lastWrite;

    friend bool operator==(const FolderEntry&, const FolderEntry&) = default;
};

[[nodiscard]] inline std::vector<FolderEntry> FolderSnapshot(const std::filesystem::path& folder) {
    std::vector<FolderEntry> entries;
    for (const std::filesystem::directory_entry& entry :
         std::filesystem::recursive_directory_iterator(folder)) {
        FolderEntry item;
        item.path = nexum::test_support::Utf8(entry.path().lexically_relative(folder));
        item.type = entry.symlink_status().type();
        if (item.type == std::filesystem::file_type::regular) {
            item.size = std::filesystem::file_size(entry.path());
            item.lastWrite = std::filesystem::last_write_time(entry.path());
        }
        entries.push_back(item);
    }
    std::ranges::sort(entries, {}, &FolderEntry::path);
    return entries;
}

} // namespace muimport::tests
