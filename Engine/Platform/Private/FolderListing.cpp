#include "Nexum/Platform/FolderListing.hpp"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

// SDL lists a folder, but it does not tell a link apart: on Linux and on macOS, the kind of a path follows
// the link (PathStatus.hpp). The standard library tells it, and gives its errors by value with
// std::error_code.
namespace nexum::platform {

namespace fs = std::filesystem;

namespace {

// A folder still to be listed: its path relative to the folder of the listing, and the same in UTF-8.
struct Pending {
    fs::path path;
    std::string text;
};

struct Walk {
    const fs::path& folder;
    std::size_t limit = 0;
    std::size_t entries = 0;
    FolderListing listing;
    std::vector<Pending> pending;
};

// How a reason names a folder of the listing: the folder itself is "it", and the caller names it.
[[nodiscard]] std::string Where(const std::string& relative) {
    return relative.empty() ? std::string("it") : "its folder " + relative;
}

// The relative path in UTF-8, with "/". On Windows, a name that is not valid UTF-16 cannot be converted, and
// the standard library throws: the exception stops at this border (INV-14).
[[nodiscard]] core::Result<std::string> Utf8Of(const fs::path& relative, const std::string& folder) {
    try {
        std::string text;
        for (const char8_t unit : relative.generic_u8string()) {
            text.push_back(static_cast<char>(unit));
        }
        return text;
    } catch (const std::system_error& error) {
        return core::MakeError("a name in " + Where(folder) +
                               " cannot be written in UTF-8: " + error.code().message());
    }
}

// Lists one folder. The folders inside go to `pending`, which the listing reads after: a loop, and not a
// recursion, so a deep tree of folders never fills the stack.
[[nodiscard]] core::Result<void> ListOne(Walk& walk, const Pending& current) {
    std::error_code error;
    fs::directory_iterator entries(walk.folder / current.path, error);
    for (const fs::directory_iterator end; !error && entries != end; entries.increment(error)) {
        if (walk.entries == walk.limit) {
            return core::MakeError("it has more than " + std::to_string(walk.limit) +
                                   " entries, counting those of the folders inside");
        }
        ++walk.entries;
        const fs::directory_entry& entry = *entries;
        fs::path path = current.path / entry.path().filename();
        auto text = Utf8Of(path, current.text);
        if (!text) {
            return tl::unexpected(text.error());
        }
        // The kind of the entry itself, without following a link: on Windows, a junction is not a folder
        // either.
        const fs::file_type type = entry.symlink_status(error).type();
        if (error) {
            return core::MakeError("the system could not give the kind of " + *text + ": " + error.message());
        }
        if (type == fs::file_type::directory) {
            walk.pending.push_back(Pending{.path = std::move(path), .text = std::move(*text)});
        } else if (type == fs::file_type::regular) {
            walk.listing.files.push_back(std::move(*text));
        } else {
            walk.listing.notFollowed.push_back(std::move(*text));
        }
    }
    if (error) {
        return core::MakeError("the system could not list " + Where(current.text) + ": " + error.message());
    }
    return {};
}

} // namespace

core::Result<FolderListing> ListFolderFiles(const fs::path& folder, std::size_t limit) {
    // The folder itself is followed if it is a link. A path that does not exist gives an error code too, with
    // the kind not_found.
    std::error_code error;
    const fs::file_type type = fs::status(folder, error).type();
    if (type == fs::file_type::not_found) {
        return core::MakeError("it does not exist");
    }
    if (error) {
        return core::MakeError("the system could not open it: " + error.message());
    }
    if (type != fs::file_type::directory) {
        return core::MakeError("it is not a folder");
    }
    // Every member is named: GCC and Clang refuse a designated initializer that leaves one out.
    Walk walk{.folder = folder, .limit = limit, .entries = 0, .listing = {}, .pending = {Pending{}}};
    while (!walk.pending.empty()) {
        const Pending current = std::move(walk.pending.back());
        walk.pending.pop_back();
        if (auto listed = ListOne(walk, current); !listed) {
            return tl::unexpected(listed.error());
        }
    }
    // The strings compare their bytes as unsigned values, so this is the order of the bytes.
    std::ranges::sort(walk.listing.files);
    std::ranges::sort(walk.listing.notFollowed);
    return std::move(walk.listing);
}

} // namespace nexum::platform
