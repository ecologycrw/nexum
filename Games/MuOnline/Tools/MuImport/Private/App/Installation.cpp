#include "MuImport/App/Installation.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ios>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "MuImport/Convert/NameEscaping.hpp"

namespace muimport::app {

namespace core = nexum::core;
namespace fs = std::filesystem;

namespace {

// The reason that the system gives for an error, in its language and its code page, which on Windows may not
// be UTF-8. The index of the cache keeps only UTF-8 without control characters, so each byte outside
// printable ASCII is written as %XX, as the names of the models are (NameEscaping.hpp), and none is lost.
[[nodiscard]] std::string SystemReason(const std::error_code& error) {
    return convert::EscapeName(error.message());
}

// The path relative to the installation, as the messages and the index write it: in UTF-8, with "/".
[[nodiscard]] std::string Utf8Of(const fs::path& relative) {
    std::string text;
    for (const char8_t unit : relative.generic_u8string()) {
        text.push_back(static_cast<char>(unit));
    }
    return text;
}

// How the messages name a folder of the installation: its relative path, or "the folder of the installation".
[[nodiscard]] std::string FolderName(const std::string& relative) {
    return relative.empty() ? std::string("the folder of the installation") : "the folder " + relative;
}

// The entry `name` of the folder `relative`, with its path in UTF-8. On Windows, the conversion of a name
// that is not valid UTF-16 throws: the exception of the standard library stops at this border (INV-14).
[[nodiscard]] core::Result<std::pair<fs::path, std::string>>
EntryPath(const fs::path& relative, const fs::path& name, const std::string& folder) {
    try {
        fs::path path = relative / name;
        std::string text = Utf8Of(path);
        return std::pair{std::move(path), std::move(text)};
    } catch (const std::system_error& error) {
        return core::MakeError("a name in " + FolderName(folder) +
                               " cannot be written in UTF-8: " + SystemReason(error.code()));
    }
}

// Lists one folder of the installation, `relative` to it. The folders inside go to `pending`, which the
// listing reads after: a loop, and not a recursion, so a deep tree of folders never fills the stack.
[[nodiscard]] core::Result<void> ListFolder(const fs::path& installation, const fs::path& relative,
                                            InstallationListing& listing, std::vector<fs::path>& pending) {
    const std::string folder = Utf8Of(relative);
    std::error_code error;
    fs::directory_iterator entries(installation / relative, error);
    for (const fs::directory_iterator end; !error && entries != end; entries.increment(error)) {
        const fs::directory_entry& entry = *entries;
        auto path = EntryPath(relative, entry.path().filename(), folder);
        if (!path) {
            return tl::unexpected(path.error());
        }
        auto& [native, text] = *path;
        // The kind of the entry itself, without following a link: on Windows, a junction is not a folder
        // either.
        const fs::file_type type = entry.symlink_status(error).type();
        if (error) {
            return core::MakeError("could not read the kind of " + text + ": " + SystemReason(error));
        }
        if (type == fs::file_type::directory) {
            pending.push_back(std::move(native));
        } else if (type == fs::file_type::regular) {
            listing.files.push_back(InstallationFile{.path = std::move(text)});
        } else {
            listing.notFollowed.push_back(std::move(text));
        }
    }
    if (error) {
        return core::MakeError("could not list " + FolderName(folder) + ": " + SystemReason(error));
    }
    return {};
}

} // namespace

core::Result<void> CheckInstallationFolder(const fs::path& folder) {
    // A path that does not exist gives an error code too, with the kind not_found.
    std::error_code error;
    const fs::file_type type = fs::status(folder, error).type();
    if (type == fs::file_type::not_found) {
        return core::MakeError("the folder of the installation does not exist");
    }
    if (error) {
        return core::MakeError("could not open the folder of the installation: " + SystemReason(error));
    }
    if (type != fs::file_type::directory) {
        return core::MakeError("the folder of the installation is not a folder");
    }
    return {};
}

core::Result<InstallationListing> ListInstallation(const fs::path& folder) {
    if (auto checked = CheckInstallationFolder(folder); !checked) {
        return tl::unexpected(checked.error());
    }
    InstallationListing listing;
    std::vector<fs::path> pending{fs::path{}};
    while (!pending.empty()) {
        const fs::path relative = std::move(pending.back());
        pending.pop_back();
        if (auto listed = ListFolder(folder, relative, listing, pending); !listed) {
            return tl::unexpected(listed.error());
        }
    }
    // The strings compare their bytes as unsigned values, so this is the order of the bytes of UTF-8.
    std::ranges::sort(listing.files, {}, &InstallationFile::path);
    std::ranges::sort(listing.notFollowed);
    return listing;
}

fs::path InstallationPath(const fs::path& folder, std::string_view relative) {
    std::u8string text;
    for (const char unit : relative) {
        text.push_back(static_cast<char8_t>(unit));
    }
    return folder / fs::path(text);
}

core::Result<std::vector<char>> ReadSourceFile(const fs::path& file, std::uint64_t limit) {
    // The size comes from the open file, at its end. The size functions of std::filesystem pass to the
    // library of MSVC a combination of options that the static analysis of clang takes for an invalid value
    // of an enumeration (clang-analyzer-optin.core.EnumCastOutOfRange), a false alarm that the analysis would
    // still stop at.
    std::ifstream input(file, std::ios::binary | std::ios::ate);
    if (!input) {
        // The stream does not say why; the system says it for a path it cannot reach.
        std::error_code error;
        static_cast<void>(fs::status(file, error));
        return core::MakeError("could not open the file" +
                               (error ? ": " + SystemReason(error) : std::string{}));
    }
    const std::streamoff end = input.tellg();
    if (end < 0) {
        return core::MakeError("could not read the size of the file");
    }
    const auto size = static_cast<std::uint64_t>(end);
    if (size > limit) {
        return core::MakeError("the file has " + std::to_string(size) + " bytes, more than the limit of " +
                               std::to_string(limit));
    }
    input.seekg(0, std::ios::beg);
    std::vector<char> bytes(static_cast<std::size_t>(size));
    input.read(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    const auto read = static_cast<std::uint64_t>(input.gcount());
    if (read != size) {
        return core::MakeError("the file ended after " + std::to_string(read) + " of its " +
                               std::to_string(size) + " bytes: it changed while it was read");
    }
    if (input.peek() != std::ifstream::traits_type::eof()) {
        return core::MakeError("the file has more than its " + std::to_string(size) +
                               " bytes: it changed while it was read");
    }
    return bytes;
}

} // namespace muimport::app
