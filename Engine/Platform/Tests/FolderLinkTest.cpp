// The listing of a folder does not follow a symbolic link, to a folder or to a file (CA-06 of slice 4), so
// the virtual file system never reads outside the folder it mounted. On Windows, creating a symbolic link
// needs a privilege that an account may not have: then the test writes "skipped:" and CTest reports this
// program as skipped, and not as passed (SKIP_REGULAR_EXPRESSION in CMakeLists.txt). The junctions of
// Windows, which any account can create, are tested in FolderListingTest.cpp.
#include <doctest/doctest.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <ios>
#include <string>
#include <system_error>
#include <vector>

#include "Nexum/Platform/FolderListing.hpp"
#include "Nexum/TestSupport/OutputFolder.hpp"

namespace {

void WriteFile(const std::filesystem::path& file) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream output(file, std::ios::binary);
    output.put('x');
    REQUIRE(output.good());
}

} // namespace

TEST_CASE("[0004-CA-06] the listing does not follow a symbolic link to a folder or to a file") {
    const std::filesystem::path root = nexum::test_support::FreshFolder("folder_link_test_output");
    const std::filesystem::path folder = root / "Mounted";
    const std::filesystem::path outside = root / "Outside";
    WriteFile(folder / "inside" / "real.bin");
    WriteFile(outside / "secret.bin");

    std::error_code error;
    std::filesystem::create_directory_symlink(outside, folder / "inside" / "Folder", error);
    if (!error) {
        std::filesystem::create_symlink(outside / "secret.bin", folder / "File.bin", error);
    }
    if (error) {
        const std::string message =
            "skipped: the system did not let the test create a symbolic link: " + error.message() + "\n";
        std::fputs(message.c_str(), stdout);
        return;
    }
    REQUIRE(std::filesystem::exists(folder / "inside" / "Folder" / "secret.bin"));
    REQUIRE(std::filesystem::exists(folder / "File.bin"));

    const auto listing = nexum::platform::ListFolderFiles(folder, 100);
    REQUIRE_MESSAGE(listing.has_value(), (listing ? std::string{} : listing.error().message));
    CHECK(listing->files == std::vector<std::string>{"inside/real.bin"});
    CHECK(listing->notFollowed == std::vector<std::string>{"File.bin", "inside/Folder"});
}
