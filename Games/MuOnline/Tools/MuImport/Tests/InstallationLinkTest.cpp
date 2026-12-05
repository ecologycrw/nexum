// The listing of the installation does not follow a symbolic link, to a folder or to a file (CA-11 of slice
// 3), so the importer never reads outside the folder. On Windows, creating a symbolic link needs a privilege
// that an account may not have: then the test writes "skipped:" and CTest reports this program as skipped,
// and not as passed (SKIP_REGULAR_EXPRESSION in CMakeLists.txt). The junctions of Windows, which any account
// can create, are tested in InstallationTest.cpp.
#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

#include <doctest/doctest.h>

#include "InstallationFolder.hpp"
#include "MuImport/App/Installation.hpp"

namespace {

using muimport::app::InstallationFile;
using muimport::app::ListInstallation;
using muimport::tests::FreshFolder;
using muimport::tests::WriteInstallationFile;

TEST_CASE("[0003-CA-11] the listing does not follow a symbolic link to a folder or to a file") {
    const std::filesystem::path root = FreshFolder("links");
    const std::filesystem::path data = root / "Data";
    const std::filesystem::path outside = root / "Outside";
    WriteInstallationFile(data, "Real/a.bmd", std::vector<std::byte>(1));
    WriteInstallationFile(outside, "b.bmd", std::vector<std::byte>(2));

    std::error_code error;
    std::filesystem::create_directory_symlink(outside, data / "Folder", error);
    if (!error) {
        std::filesystem::create_symlink(outside / "b.bmd", data / "File.bmd", error);
    }
    if (error) {
        const std::string message =
            "skipped: the system did not let the test create a symbolic link: " + error.message() + "\n";
        std::fputs(message.c_str(), stdout);
        return;
    }
    REQUIRE(std::filesystem::exists(data / "Folder" / "b.bmd"));

    const auto listing = ListInstallation(data);
    REQUIRE(listing.has_value());
    CHECK(listing->files == std::vector<InstallationFile>{{.path = "Real/a.bmd"}});
    CHECK(listing->notFollowed == std::vector<std::string>{"File.bmd", "Folder"});
}

} // namespace
