// The folder of the cache (CA-11 and CA-13 of slice 3): a cache that is the installation, is inside it or
// holds it is refused, also through a link; the results and the index are written, removed and read only
// inside the cache, also when a link in the cache points outside it; and the glTF of the export is never
// written inside the cache.
#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "InstallationFolder.hpp"
#include "MuImport/Output/CacheFolder.hpp"
#include "Nexum/Assets/CacheIndex.hpp"

namespace {

using Bytes = std::vector<std::byte>;
using muimport::output::CacheFolder;
using muimport::tests::FileContent;
using muimport::tests::FolderSnapshot;
using muimport::tests::FreshFolder;
using muimport::tests::LinkFolder;
using muimport::tests::WriteInstallationFile;

constexpr const char* kInside =
    "the cache is the folder of the installation or is inside it, and the importer never writes in the "
    "installation";
constexpr const char* kHolds =
    "the cache holds the folder of the installation, and the importer never writes in the installation";

[[nodiscard]] Bytes Filled(std::size_t size, std::byte value) {
    return Bytes(size, value);
}

[[nodiscard]] std::string Refusal(const std::filesystem::path& installation,
                                  const std::filesystem::path& cache) {
    const auto checked = CacheFolder::Check(installation, cache);
    REQUIRE_FALSE(checked.has_value());
    return checked.error().message;
}

[[nodiscard]] CacheFolder Created(const std::filesystem::path& installation,
                                  const std::filesystem::path& cache) {
    auto checked = CacheFolder::Check(installation, cache);
    REQUIRE_MESSAGE(checked.has_value(), (checked ? std::string{} : checked.error().message));
    const auto created = checked->Create();
    REQUIRE_MESSAGE(created.has_value(), (created ? std::string{} : created.error().message));
    return std::move(*checked);
}

TEST_CASE("[0003-CA-11] a cache that is the installation, is inside it or holds it is refused") {
    const std::filesystem::path root = FreshFolder("cache_place");
    const std::filesystem::path data = root / "Data";
    WriteInstallationFile(data, "Sub/a.bmd", Filled(1, std::byte{1}));
    WriteInstallationFile(root, "file.txt", Filled(1, std::byte{1}));
    LinkFolder(root / "Link", data);

    CHECK(Refusal(data, data) == kInside);
    CHECK(Refusal(data, data / "cache") == kInside);
    CHECK(Refusal(data, data / "Sub" / "deeper" / "cache") == kInside);
    CHECK(Refusal(data, root / "Other" / ".." / "Data" / "cache") == kInside);
    // Through a link to the installation, which only the resolved path shows.
    CHECK(Refusal(data, root / "Link" / "cache") == kInside);
    // The capitals count as small letters, so a cache that might be inside the installation is refused.
    CHECK(Refusal(data, root / "DATA" / "cache") == kInside);
    CHECK(Refusal(data, root) == kHolds);
    CHECK(Refusal(data / "Sub", root / "Data") == kHolds);
    CHECK(Refusal(data, root / "file.txt") == "the cache is not a folder");

    // A folder whose name starts with the name of the installation is another folder.
    CHECK(CacheFolder::Check(data, root / "Data2").has_value());
    CHECK(CacheFolder::Check(data, root / "Cache" / "mu").has_value());
}

TEST_CASE("[0003-CA-11] the results and the index are written and removed inside the cache") {
    const std::filesystem::path root = FreshFolder("cache_writing");
    std::filesystem::create_directories(root / "Data");
    CacheFolder cache = Created(root / "Data", root / "Cache" / "mu");
    const std::filesystem::path folder = root / "Cache" / "mu";
    CHECK(std::filesystem::is_directory(folder));

    const Bytes result = Filled(5, std::byte{7});
    REQUIRE(cache.WriteResult("models/monster/a.nxmodel", result));
    CHECK(FileContent(folder / "models" / "monster" / "a.nxmodel") == result);
    CHECK(cache.HasResult("models/monster/a.nxmodel", 5));
    CHECK_FALSE(cache.HasResult("models/monster/a.nxmodel", 4));
    CHECK_FALSE(cache.HasResult("models/monster/b.nxmodel", 0));

    // Written again over the file that is there.
    const Bytes other = Filled(3, std::byte{9});
    REQUIRE(cache.WriteResult("models/monster/a.nxmodel", other));
    CHECK(FileContent(folder / "models" / "monster" / "a.nxmodel") == other);

    REQUIRE(cache.RemoveResult("models/monster/a.nxmodel"));
    CHECK_FALSE(std::filesystem::exists(folder / "models" / "monster" / "a.nxmodel"));
    // Nothing to remove.
    CHECK(cache.RemoveResult("models/monster/a.nxmodel"));

    const auto none = cache.ReadIndex();
    REQUIRE(none.has_value());
    CHECK_FALSE(none->has_value());
    const nexum::assets::CacheIndex index{.conversionVersion = 1, .entries = {}};
    const auto bytes = nexum::assets::WriteCacheIndex(index);
    REQUIRE(bytes.has_value());
    REQUIRE(cache.WriteIndex(*bytes));
    CHECK(FileContent(folder / "cache.nxindex") == *bytes);
    CHECK_FALSE(std::filesystem::exists(folder / "cache.nxindex.new"));
    const auto read = cache.ReadIndex();
    REQUIRE(read.has_value());
    CHECK(*read == index);
}

TEST_CASE("[0003-CA-11] a folder in the place of a result is neither replaced nor removed") {
    const std::filesystem::path root = FreshFolder("cache_folder_result");
    std::filesystem::create_directories(root / "Data");
    const CacheFolder cache = Created(root / "Data", root / "Cache");
    WriteInstallationFile(root / "Cache" / "models" / "a.nxmodel", "inside.txt", Filled(1, std::byte{1}));

    const std::string reason = "the result models/a.nxmodel is a folder, and the importer removes only files";
    const auto written = cache.WriteResult("models/a.nxmodel", Filled(2, std::byte{2}));
    REQUIRE_FALSE(written.has_value());
    CHECK(written.error().message == reason);
    const auto removed = cache.RemoveResult("models/a.nxmodel");
    REQUIRE_FALSE(removed.has_value());
    CHECK(removed.error().message == reason);
    CHECK_FALSE(cache.HasResult("models/a.nxmodel", 0));
    CHECK(std::filesystem::exists(root / "Cache" / "models" / "a.nxmodel" / "inside.txt"));
}

TEST_CASE("[0003-CA-11] the start of a result is read inside the cache, and only of a file") {
    const std::filesystem::path root = FreshFolder("cache_result_start");
    std::filesystem::create_directories(root / "Data");
    const CacheFolder cache = Created(root / "Data", root / "Cache");
    const Bytes result{std::byte{1}, std::byte{2}, std::byte{3}, std::byte{4}, std::byte{5}, std::byte{6}};
    REQUIRE(cache.WriteResult("models/a.nxmodel", result));

    const auto start = cache.ReadResultStart("models/a.nxmodel", 4);
    REQUIRE_MESSAGE(start.has_value(), (start ? std::string{} : start.error().message));
    CHECK(*start == Bytes(result.begin(), result.begin() + 4));
    const auto whole = cache.ReadResultStart("models/a.nxmodel", 100);
    REQUIRE_MESSAGE(whole.has_value(), (whole ? std::string{} : whole.error().message));
    CHECK(*whole == result);

    const auto missing = cache.ReadResultStart("models/b.nxmodel", 4);
    REQUIRE_FALSE(missing.has_value());
    CHECK(missing.error().message == "the result models/b.nxmodel does not exist");
    const auto folder = cache.ReadResultStart("models", 4);
    REQUIRE_FALSE(folder.has_value());
    CHECK(folder.error().message == "the result models is not a file, and the importer reads only files");
}

TEST_CASE(
    "[0003-CA-11] a result whose folder is a link to outside the cache is neither written nor removed") {
    const std::filesystem::path root = FreshFolder("cache_link_out");
    std::filesystem::create_directories(root / "Data");
    const std::filesystem::path outside = root / "Outside";
    const Bytes victim = Filled(4, std::byte{4});
    WriteInstallationFile(outside, "monster/a.nxmodel", victim);
    const CacheFolder cache = Created(root / "Data", root / "Cache");
    LinkFolder(root / "Cache" / "models", outside);
    const auto before = FolderSnapshot(outside);

    const std::string reason =
        "the result models/monster/a.nxmodel is not inside the folder of the cache after "
        "the links of its folders are resolved";
    const auto written = cache.WriteResult("models/monster/a.nxmodel", Filled(2, std::byte{2}));
    REQUIRE_FALSE(written.has_value());
    CHECK(written.error().message == reason);
    const auto created = cache.WriteResult("models/other/b.nxmodel", Filled(2, std::byte{2}));
    REQUIRE_FALSE(created.has_value());
    CHECK(created.error().message ==
          "the result models/other/b.nxmodel is not inside the folder of the cache after the links of its "
          "folders are resolved");
    const auto removed = cache.RemoveResult("models/monster/a.nxmodel");
    REQUIRE_FALSE(removed.has_value());
    CHECK(removed.error().message == reason);
    CHECK_FALSE(cache.HasResult("models/monster/a.nxmodel", victim.size()));

    CHECK(FolderSnapshot(outside) == before);
    CHECK(FileContent(outside / "monster" / "a.nxmodel") == victim);
}

TEST_CASE("[0003-CA-11] a result whose folder is a link to another folder of the cache is written there") {
    const std::filesystem::path root = FreshFolder("cache_link_in");
    std::filesystem::create_directories(root / "Data");
    const CacheFolder cache = Created(root / "Data", root / "Cache");
    std::filesystem::create_directories(root / "Cache" / "real");
    LinkFolder(root / "Cache" / "models", root / "Cache" / "real");

    const Bytes result = Filled(6, std::byte{6});
    REQUIRE(cache.WriteResult("models/a.nxmodel", result));
    CHECK(FileContent(root / "Cache" / "real" / "a.nxmodel") == result);
    CHECK(cache.HasResult("models/a.nxmodel", result.size()));
    REQUIRE(cache.RemoveResult("models/a.nxmodel"));
    CHECK_FALSE(std::filesystem::exists(root / "Cache" / "real" / "a.nxmodel"));
}

TEST_CASE("[0003-CA-11] an index that cannot be used is refused with the reason") {
    const std::filesystem::path root = FreshFolder("cache_bad_index");
    std::filesystem::create_directories(root / "Data");
    const CacheFolder cache = Created(root / "Data", root / "Cache");
    const Bytes garbage = Filled(3, std::byte{'X'});
    WriteInstallationFile(root / "Cache", "cache.nxindex", garbage);

    const std::string startAgain = "; to start the cache again, delete its folder or choose another one";
    const auto read = cache.ReadIndex();
    REQUIRE_FALSE(read.has_value());
    CHECK(read.error().message == "the index of the cache is not valid: " +
                                      nexum::assets::ParseCacheIndex(garbage).error().message + startAgain);

    // A folder in the place of the index.
    std::filesystem::remove(root / "Cache" / "cache.nxindex");
    std::filesystem::create_directories(root / "Cache" / "cache.nxindex");
    const auto folder = cache.ReadIndex();
    REQUIRE_FALSE(folder.has_value());
    CHECK(folder.error().message ==
          "the index of the cache is not a file, and the importer reads only files" + startAgain);
}

TEST_CASE("[0003-CA-13] the export opens only a cache that exists, and reads its results") {
    const std::filesystem::path root = FreshFolder("cache_open");
    const Bytes result = Filled(6, std::byte{6});
    WriteInstallationFile(root / "Cache", "models/a.nxmodel", result);
    WriteInstallationFile(root, "file.txt", Filled(1, std::byte{1}));

    const auto missing = CacheFolder::Open(root / "None");
    REQUIRE_FALSE(missing.has_value());
    CHECK(missing.error().message == "the folder of the cache does not exist");
    const auto file = CacheFolder::Open(root / "file.txt");
    REQUIRE_FALSE(file.has_value());
    CHECK(file.error().message == "the cache is not a folder");

    const auto cache = CacheFolder::Open(root / "Cache");
    REQUIRE(cache.has_value());
    const auto read = cache->ReadResult("models/a.nxmodel", result.size());
    REQUIRE(read.has_value());
    REQUIRE(read->has_value());
    CHECK(**read == result);
    const auto absent = cache->ReadResult("models/b.nxmodel", result.size());
    REQUIRE(absent.has_value());
    CHECK_FALSE(absent->has_value());
    const auto absentFolder = cache->ReadResult("textures/none/b.jpg.ktx2", result.size());
    REQUIRE(absentFolder.has_value());
    CHECK_FALSE(absentFolder->has_value());

    // Larger than the limit, which is checked before anything is read.
    const auto large = cache->ReadResult("models/a.nxmodel", result.size() - 1);
    REQUIRE_FALSE(large.has_value());
    CHECK(large.error().message.starts_with("could not read the result models/a.nxmodel: "));
    CHECK(large.error().message.ends_with(" has 6 bytes, more than the limit of 5"));
    // A folder in the place of the result.
    const auto folder = cache->ReadResult("models", result.size());
    REQUIRE_FALSE(folder.has_value());
    CHECK(folder.error().message == "the result models is not a file, and the export reads only files");
}

TEST_CASE(
    "[0003-CA-13] the export reads nothing through a folder of the cache that is a link to outside it") {
    const std::filesystem::path root = FreshFolder("cache_read_link_out");
    WriteInstallationFile(root / "Outside", "a.jpg.ktx2", Filled(4, std::byte{4}));
    std::filesystem::create_directories(root / "Cache" / "textures");
    LinkFolder(root / "Cache" / "textures" / "monster", root / "Outside");
    const auto cache = CacheFolder::Open(root / "Cache");
    REQUIRE(cache.has_value());

    const auto read = cache->ReadResult("textures/monster/a.jpg.ktx2", 4);
    REQUIRE_FALSE(read.has_value());
    CHECK(read.error().message ==
          "the result textures/monster/a.jpg.ktx2 is not inside the folder of the cache after the links of "
          "its folders are resolved");
}

TEST_CASE("[0003-CA-13] the glTF is never written inside the cache") {
    const std::filesystem::path root = FreshFolder("cache_outside");
    std::filesystem::create_directories(root / "Cache" / "models");
    std::filesystem::create_directories(root / "Build");
    LinkFolder(root / "ToCache", root / "Cache");
    const auto cache = CacheFolder::Open(root / "Cache");
    REQUIRE(cache.has_value());

    const std::string reason = "the file of the glTF would be inside the cache, which only the import writes";
    for (const std::filesystem::path& inside :
         {root / "Cache" / "a.glb", root / "Cache" / "models" / "a.glb", root / "Cache" / "new" / "a.glb",
          root / "Build" / ".." / "Cache" / "a.glb", root / "ToCache" / "a.glb", root / "CACHE" / "a.glb"}) {
        CAPTURE(inside.string());
        const auto checked = cache->CheckOutside(inside);
        REQUIRE_FALSE(checked.has_value());
        CHECK(checked.error().message == reason);
    }
    CHECK(cache->CheckOutside(root / "Build" / "a.glb").has_value());
    CHECK(cache->CheckOutside(root / "Cache2" / "a.glb").has_value());
    CHECK(cache->CheckOutside(root / "a.glb").has_value());
}

} // namespace
