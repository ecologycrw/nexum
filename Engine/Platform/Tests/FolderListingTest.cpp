// The listing of the files of a folder, which the virtual file system reads once when it mounts a folder
// (CA-06 of slice 4): the relative paths in UTF-8 with "/", in the order of the bytes, a link never followed,
// the limit of entries and the refusals, whose reasons never name the folder itself.
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <ios>
#include <string>
#include <string_view>
#include <vector>

#include "Nexum/Platform/FolderListing.hpp"
#include "Nexum/TestSupport/OutputFolder.hpp"

using nexum::platform::FolderListing;
using nexum::platform::ListFolderFiles;

namespace {

constexpr std::size_t kNoLimit = 1'000;

// A folder of its own inside the build folder of the tests, emptied at the start of each test.
std::filesystem::path FreshFolder(const char* name) {
    return nexum::test_support::FreshFolder("folder_listing_test_output", name);
}

// Writes a file of one byte with the C++ library, outside the code under test, making its folders first.
void WriteFile(const std::filesystem::path& file) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream output(file, std::ios::binary);
    output.put('x');
    REQUIRE(output.good());
}

FolderListing ListingOf(const std::filesystem::path& folder, std::size_t limit = kNoLimit) {
    auto listing = ListFolderFiles(folder, limit);
    REQUIRE_MESSAGE(listing.has_value(), (listing ? std::string{} : listing.error().message));
    return std::move(*listing);
}

std::string ReasonOf(const std::filesystem::path& folder, std::size_t limit = kNoLimit) {
    const auto listing = ListFolderFiles(folder, limit);
    REQUIRE_FALSE(listing.has_value());
    return listing.error().message;
}

// Makes `link` a link to the folder `target`: on Windows, a junction, which any account can create with the
// command of the system, because the standard library cannot; elsewhere, a symbolic link. The symbolic links
// of Windows need a privilege, and FolderLinkTest.cpp tests them in a program of its own.
void LinkFolder(const std::filesystem::path& link, const std::filesystem::path& target) {
#ifdef _WIN32
    const std::string command = "mklink /J \"" + link.string() + "\" \"" + target.string() + "\" >NUL";
    REQUIRE(std::system(command.c_str()) == 0);
#else
    std::filesystem::create_directory_symlink(target, link);
#endif
    REQUIRE(std::filesystem::exists(link / "secret.bin"));
}

} // namespace

TEST_CASE("the listing gives every file of the folder and of the folders inside, relative and with /") {
    const std::filesystem::path folder = FreshFolder("files");
    WriteFile(folder / "b.bin");
    WriteFile(folder / "A.BIN");
    WriteFile(folder / "models" / "monster" / "Monster01.nxmodel");
    WriteFile(folder / "models" / "item.nxmodel");
    WriteFile(folder / "textures" / "a.nxtexture");
    std::filesystem::create_directories(folder / "empty" / "deeper");

    const FolderListing listing = ListingOf(folder);
    // The order of the bytes: the capital letters come before the small ones.
    CHECK(listing.files == std::vector<std::string>{"A.BIN", "b.bin", "models/item.nxmodel",
                                                    "models/monster/Monster01.nxmodel",
                                                    "textures/a.nxtexture"});
    CHECK(listing.notFollowed.empty());
}

TEST_CASE("the listing of an empty folder is empty") {
    const FolderListing listing = ListingOf(FreshFolder("empty"));
    CHECK(listing.files.empty());
    CHECK(listing.notFollowed.empty());
}

TEST_CASE("a name with letters outside ASCII comes in UTF-8") {
    const std::filesystem::path folder = FreshFolder("utf8");
    WriteFile(folder / std::filesystem::path(u8"pasta-ç") / std::filesystem::path(u8"gravação-ñ-日本.bin"));

    const FolderListing listing = ListingOf(folder);
    std::string expected;
    for (const char8_t unit : std::u8string_view(u8"pasta-ç/gravação-ñ-日本.bin")) {
        expected.push_back(static_cast<char>(unit));
    }
    REQUIRE(listing.files.size() == 1);
    CHECK(listing.files.front() == expected);
}

TEST_CASE("[0004-CA-06] a link to a folder outside is not followed, and nothing outside is listed") {
    const std::filesystem::path root = FreshFolder("link");
    const std::filesystem::path folder = root / "Mounted";
    WriteFile(folder / "real.bin");
    WriteFile(root / "Outside" / "secret.bin");
    LinkFolder(folder / "Linked", root / "Outside");

    const FolderListing listing = ListingOf(folder);
    CHECK(listing.files == std::vector<std::string>{"real.bin"});
    CHECK(listing.notFollowed == std::vector<std::string>{"Linked"});
}

TEST_CASE("[0004-CA-06] the folder itself may be a link, which the caller chose") {
    const std::filesystem::path root = FreshFolder("folder_is_link");
    WriteFile(root / "Real" / "secret.bin");
    LinkFolder(root / "Linked", root / "Real");

    const FolderListing listing = ListingOf(root / "Linked");
    CHECK(listing.files == std::vector<std::string>{"secret.bin"});
    CHECK(listing.notFollowed.empty());
}

TEST_CASE("every entry counts toward the limit, the folders inside too") {
    const std::filesystem::path folder = FreshFolder("limit");
    // Five entries: three files, a folder and the file inside it.
    WriteFile(folder / "a.bin");
    WriteFile(folder / "b.bin");
    WriteFile(folder / "c.bin");
    WriteFile(folder / "inside" / "d.bin");

    CHECK(ListingOf(folder, 5).files.size() == 4);
    CHECK(ReasonOf(folder, 4) == "it has more than 4 entries, counting those of the folders inside");
    CHECK(ReasonOf(folder, 0) == "it has more than 0 entries, counting those of the folders inside");
    CHECK(ListingOf(FreshFolder("limit_empty"), 0).files.empty());
}

TEST_CASE("a folder that does not exist, or a file, is refused, and the reason does not name it") {
    const std::filesystem::path root = FreshFolder("refused_folder_name");
    CHECK(ReasonOf(root / "missing_name") == "it does not exist");
    WriteFile(root / "file_name.bin");
    CHECK(ReasonOf(root / "file_name.bin") == "it is not a folder");
}

#ifdef _WIN32
// On Windows, a name is UTF-16, and one with half of a pair of UTF-16 units has no UTF-8 form.
TEST_CASE("on Windows, a name that cannot be written in UTF-8 is refused, with its folder") {
    const std::filesystem::path folder = FreshFolder("not_utf8");
    const std::wstring name{L'a', static_cast<wchar_t>(0xD800), L'.', L'b', L'i', L'n'};
    WriteFile(folder / "inside" / std::filesystem::path(name));

    const std::string reason = ReasonOf(folder);
    CHECK(reason.starts_with("a name in its folder inside cannot be written in UTF-8: "));
    CHECK(reason.find("not_utf8") == std::string::npos);
}
#endif

#ifdef __linux__
// On Linux, a name is a sequence of bytes: the listing gives them as they are, and the caller checks them.
TEST_CASE("on Linux, a name that is not UTF-8 keeps its bytes") {
    const std::filesystem::path folder = FreshFolder("bytes");
    WriteFile(folder / std::filesystem::path(std::string("a\xFF.bin")));

    const FolderListing listing = ListingOf(folder);
    CHECK(listing.files == std::vector<std::string>{std::string("a\xFF.bin")});
}
#endif
