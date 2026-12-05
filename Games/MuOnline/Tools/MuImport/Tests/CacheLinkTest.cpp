// A symbolic link in the place of a result, of the index or of the report of the cache (CA-11 and CA-12 of
// slice 3): the import never reads, writes or removes through it. It is not a result, and it is replaced, or
// removed, and never what it points to; in the place of the index, it is refused. On Windows, creating a
// symbolic link needs a privilege that an account may not have: then the test writes "skipped:" and CTest
// reports this program as skipped, and not as passed (SKIP_REGULAR_EXPRESSION in CMakeLists.txt).
#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

#include <doctest/doctest.h>

#include "InstallationFolder.hpp"
#include "MuImport/Output/CacheFolder.hpp"

namespace {

namespace fs = std::filesystem;

using Bytes = std::vector<std::byte>;
using muimport::output::CacheFolder;
using muimport::tests::FileContent;
using muimport::tests::FreshFolder;
using muimport::tests::WriteInstallationFile;

TEST_CASE("[0003-CA-11] a symbolic link in the place of a result is replaced or removed, never followed") {
    const fs::path root = FreshFolder("cache_file_link");
    fs::create_directories(root / "Data");
    const Bytes victim(4, std::byte{'V'});
    WriteInstallationFile(root / "Outside", "victim.nxmodel", victim);
    auto cache = CacheFolder::Check(root / "Data", root / "Cache");
    REQUIRE(cache.has_value());
    REQUIRE(cache->Create());
    fs::create_directories(root / "Cache" / "models");

    std::error_code error;
    fs::create_symlink(root / "Outside" / "victim.nxmodel", root / "Cache" / "models" / "a.nxmodel", error);
    if (!error) {
        fs::create_symlink(root / "Outside" / "victim.nxmodel", root / "Cache" / "models" / "b.nxmodel",
                           error);
    }
    if (error) {
        const std::string message =
            "skipped: the system did not let the test create a symbolic link: " + error.message() + "\n";
        std::fputs(message.c_str(), stdout);
        return;
    }

    CHECK_FALSE(cache->HasResult("models/a.nxmodel", victim.size()));
    const Bytes result(2, std::byte{'R'});
    REQUIRE(cache->WriteResult("models/a.nxmodel", result));
    CHECK(fs::symlink_status(root / "Cache" / "models" / "a.nxmodel").type() == fs::file_type::regular);
    CHECK(FileContent(root / "Cache" / "models" / "a.nxmodel") == result);
    REQUIRE(cache->RemoveResult("models/b.nxmodel"));
    CHECK(fs::symlink_status(root / "Cache" / "models" / "b.nxmodel").type() == fs::file_type::not_found);
    CHECK(FileContent(root / "Outside" / "victim.nxmodel") == victim);
}

TEST_CASE("[0003-CA-11] a symbolic link in the place of the index is refused, never followed") {
    const fs::path root = FreshFolder("cache_index_link");
    fs::create_directories(root / "Data");
    WriteInstallationFile(root / "Outside", "victim.nxindex", Bytes(4, std::byte{'V'}));
    auto cache = CacheFolder::Check(root / "Data", root / "Cache");
    REQUIRE(cache.has_value());
    REQUIRE(cache->Create());

    std::error_code error;
    fs::create_symlink(root / "Outside" / "victim.nxindex", root / "Cache" / "cache.nxindex", error);
    if (error) {
        const std::string message =
            "skipped: the system did not let the test create a symbolic link: " + error.message() + "\n";
        std::fputs(message.c_str(), stdout);
        return;
    }

    const auto read = cache->ReadIndex();
    REQUIRE_FALSE(read.has_value());
    CHECK(
        read.error().message ==
        "the index of the cache is not a file, and the importer reads only files; to start the cache again, "
        "delete its folder or choose another one");
}

TEST_CASE("[0003-CA-12] a symbolic link in the place of the report is replaced, never followed") {
    const fs::path root = FreshFolder("cache_report_link");
    fs::create_directories(root / "Data");
    const Bytes victim(4, std::byte{'V'});
    WriteInstallationFile(root / "Outside", "victim.txt", victim);
    auto cache = CacheFolder::Check(root / "Data", root / "Cache");
    REQUIRE(cache.has_value());
    REQUIRE(cache->Create());

    std::error_code error;
    const fs::path report = root / "Cache" / muimport::output::kImportReportName;
    fs::create_symlink(root / "Outside" / "victim.txt", report, error);
    if (error) {
        const std::string message =
            "skipped: the system did not let the test create a symbolic link: " + error.message() + "\n";
        std::fputs(message.c_str(), stdout);
        return;
    }

    REQUIRE(cache->WriteReport("the report\n"));
    CHECK(fs::symlink_status(report).type() == fs::file_type::regular);
    CHECK(FileContent(report) == Bytes{std::byte{'t'}, std::byte{'h'}, std::byte{'e'}, std::byte{' '},
                                       std::byte{'r'}, std::byte{'e'}, std::byte{'p'}, std::byte{'o'},
                                       std::byte{'r'}, std::byte{'t'}, std::byte{'\n'}});
    CHECK(FileContent(root / "Outside" / "victim.txt") == victim);
}

} // namespace
