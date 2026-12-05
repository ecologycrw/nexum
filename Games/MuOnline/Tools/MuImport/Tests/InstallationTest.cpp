// The installation as the importer sees it (CA-11 of slice 3): the listing of every file, in the order of the
// bytes of their paths, without following a junction of Windows; the folder that must exist; and the reading
// of one file, with its limit checked before the content. The links of the other kinds are tested in
// InstallationLinkTest.cpp.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "InstallationFolder.hpp"
#include "MuImport/App/Installation.hpp"

namespace {

using Bytes = std::vector<std::byte>;
using muimport::app::CheckInstallationFolder;
using muimport::app::InstallationFile;
using muimport::app::kLargestSourceFile;
using muimport::app::ListInstallation;
using muimport::app::ReadSourceFile;
using muimport::tests::FreshFolder;
using muimport::tests::WriteInstallationFile;

// A file of `size` bytes, each its place modulo 251, so a byte out of place shows.
[[nodiscard]] Bytes Numbered(std::size_t size) {
    Bytes bytes(size);
    for (std::size_t at = 0; at < size; ++at) {
        bytes[at] = static_cast<std::byte>(at % 251U);
    }
    return bytes;
}

TEST_CASE(
    "[0003-CA-11] the listing has every file of every folder, in the order of the bytes of their paths") {
    const std::filesystem::path folder = FreshFolder("listing");
    WriteInstallationFile(folder, "readme.txt", Numbered(3));
    WriteInstallationFile(folder, "Monster/b.bmd", Numbered(5));
    WriteInstallationFile(folder, "Monster/A.bmd", Numbered(1));
    WriteInstallationFile(folder, "Monster/Deep/x.OZJ", Numbered(2));
    WriteInstallationFile(folder, "Interface/a.OZT", Numbered(4));
    WriteInstallationFile(folder, "Zone.bmd", Numbered(0));
    // "Été", whose bytes in UTF-8 come after every ASCII letter.
    WriteInstallationFile(folder, "\xC3\x89t\xC3\xA9/a.bmd", Numbered(6));
    std::filesystem::create_directories(folder / "Empty" / "Inside");

    const auto listing = ListInstallation(folder);
    REQUIRE(listing.has_value());
    CHECK(listing->files == std::vector<InstallationFile>{
                                {.path = "Interface/a.OZT"},
                                {.path = "Monster/A.bmd"},
                                {.path = "Monster/Deep/x.OZJ"},
                                {.path = "Monster/b.bmd"},
                                {.path = "Zone.bmd"},
                                {.path = "readme.txt"},
                                {.path = "\xC3\x89t\xC3\xA9/a.bmd"},
                            });
    CHECK(listing->notFollowed.empty());
}

#ifdef _WIN32
// A junction is a link to a folder that any account of Windows can create, and the standard library gives it
// a kind of its own. The command of the system creates it, because the standard library cannot.
TEST_CASE("[0003-CA-11] the listing does not follow a junction of Windows") {
    const std::filesystem::path root = FreshFolder("junction");
    const std::filesystem::path data = root / "Data";
    const std::filesystem::path outside = root / "Outside";
    WriteInstallationFile(data, "Real/a.bmd", Numbered(1));
    WriteInstallationFile(outside, "b.bmd", Numbered(2));
    const std::string command =
        "mklink /J \"" + (data / "Junction").string() + "\" \"" + outside.string() + "\" >NUL";
    REQUIRE(std::system(command.c_str()) == 0);
    REQUIRE(std::filesystem::exists(data / "Junction" / "b.bmd"));

    const auto listing = ListInstallation(data);
    REQUIRE(listing.has_value());
    CHECK(listing->files == std::vector<InstallationFile>{{.path = "Real/a.bmd"}});
    CHECK(listing->notFollowed == std::vector<std::string>{"Junction"});
}
#endif

TEST_CASE("[0003-CA-11] the folder of the installation must exist and be a folder") {
    const std::filesystem::path folder = FreshFolder("not_a_folder");
    WriteInstallationFile(folder, "file.bmd", Numbered(1));
    CHECK(CheckInstallationFolder(folder));

    const auto missing = CheckInstallationFolder(folder / "missing");
    REQUIRE_FALSE(missing.has_value());
    CHECK(missing.error().message == "the folder of the installation does not exist");
    const auto file = CheckInstallationFolder(folder / "file.bmd");
    REQUIRE_FALSE(file.has_value());
    CHECK(file.error().message == "the folder of the installation is not a folder");

    const auto listing = ListInstallation(folder / "file.bmd");
    REQUIRE_FALSE(listing.has_value());
    CHECK(listing.error().message == "the folder of the installation is not a folder");
}

TEST_CASE("[0003-CA-11] a file is read whole up to its limit, and refused above it before it is read") {
    const std::filesystem::path folder = FreshFolder("reading");
    const Bytes content = Numbered(10);
    WriteInstallationFile(folder, "ten.bmd", content);

    const auto read = ReadSourceFile(folder / "ten.bmd", 10);
    REQUIRE(read.has_value());
    CHECK(std::ranges::equal(std::as_bytes(std::span<const char>(*read)), content));

    const auto larger = ReadSourceFile(folder / "ten.bmd", 9);
    REQUIRE_FALSE(larger.has_value());
    CHECK(larger.error().message == "the file has 10 bytes, more than the limit of 9");

    WriteInstallationFile(folder, "empty.bmd", Bytes{});
    const auto empty = ReadSourceFile(folder / "empty.bmd", 0);
    REQUIRE(empty.has_value());
    CHECK(empty->empty());

    const auto missing = ReadSourceFile(folder / "missing.bmd", 10);
    REQUIRE_FALSE(missing.has_value());
    CHECK(missing.error().message.starts_with("could not open the file: "));

    // The limit of the importer: 128 MiB.
    CHECK(kLargestSourceFile == 134'217'728U);
}

} // namespace
