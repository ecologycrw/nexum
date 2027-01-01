// A folder of the disk as a source of the VFS (CA-06 of slice 4): its files found by the VFS, a link inside
// it that is not followed, so nothing outside the folder is read, and the refusals of the folder and of a
// file. The rules of the VFS itself are in Engine/Assets/Tests/VfsTest.cpp.
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <ios>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Nexum/AssetLoading/FolderSource.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/TestSupport/OutputFolder.hpp"

using nexum::asset_loading::FolderSource;
using nexum::assets::Vfs;
using nexum::assets::VfsSource;

namespace {

constexpr std::size_t kLimit = 1024;

std::string TextOf(const std::vector<std::byte>& bytes) {
    std::string text;
    for (const std::byte unit : bytes) {
        text.push_back(static_cast<char>(unit));
    }
    return text;
}

// The content of the file, which must be found.
std::string ContentOf(const Vfs& vfs, std::string_view name) {
    const auto bytes = vfs.Read(name, kLimit);
    REQUIRE_MESSAGE(bytes.has_value(), (bytes ? std::string{} : bytes.error().message));
    return TextOf(*bytes);
}

// The reason of the refusal of the reading, which must be refused; Find gives the same.
std::string ReasonOf(const Vfs& vfs, std::string_view name) {
    const auto bytes = vfs.Read(name, kLimit);
    REQUIRE_FALSE(bytes.has_value());
    const auto found = vfs.Find(name);
    REQUIRE_FALSE(found.has_value());
    CHECK(found.error().message == bytes.error().message);
    return bytes.error().message;
}

void MountOrFail(Vfs& vfs, std::unique_ptr<VfsSource> source, std::int32_t priority) {
    const auto mounted = vfs.Mount(std::move(source), priority);
    REQUIRE_MESSAGE(mounted.has_value(), (mounted ? std::string{} : mounted.error().message));
}

// A folder of its own inside the build folder of the tests, emptied at the start of each test.
std::filesystem::path FreshFolder(const char* name) {
    return nexum::test_support::FreshFolder("folder_source_test_output", name);
}

// Writes the text as the whole file with the C++ library, outside the code under test, making its folders.
void WriteFile(const std::filesystem::path& file, std::string_view text) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream output(file, std::ios::binary);
    output.write(text.data(), static_cast<std::streamsize>(text.size()));
    REQUIRE(output.good());
}

std::unique_ptr<FolderSource> OpenFolder(const std::filesystem::path& folder) {
    auto source = FolderSource::Open(folder);
    REQUIRE_MESSAGE(source.has_value(), (source ? std::string{} : source.error().message));
    return std::move(*source);
}

// Makes `link` a link to the folder `target`: on Windows, a junction, which any account can create with the
// command of the system; elsewhere, a symbolic link. The listing does not follow either
// (Engine/Platform/Tests/FolderListingTest.cpp and FolderLinkTest.cpp).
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

TEST_CASE("[0004-CA-06] a file is found without telling apart the capital and the small ASCII letters") {
    const std::filesystem::path folder = FreshFolder("case");
    WriteFile(folder / "Models" / "Monster" / "Monster01.nxmodel", "monster");
    Vfs vfs;
    MountOrFail(vfs, OpenFolder(folder), 0);

    CHECK(ContentOf(vfs, "Models/Monster/Monster01.nxmodel") == "monster");
    CHECK(ContentOf(vfs, "models/monster/monster01.nxmodel") == "monster");
    CHECK(ContentOf(vfs, "MODELS/MONSTER/MONSTER01.NXMODEL") == "monster");
    CHECK(vfs.Find("models/MONSTER/monster01.NXmodel").has_value());
}

TEST_CASE("[0004-CA-06] a link inside the mounted folder is not followed, and nothing outside it is read") {
    const std::filesystem::path root = FreshFolder("link");
    const std::filesystem::path folder = root / "Cache";
    WriteFile(folder / "real.bin", "real");
    WriteFile(root / "Outside" / "secret.bin", "secret");
    LinkFolder(folder / "Linked", root / "Outside");

    std::unique_ptr<FolderSource> source = OpenFolder(folder);
    CHECK(std::vector<std::string>(source->NotFollowed().begin(), source->NotFollowed().end()) ==
          std::vector<std::string>{"Linked"});
    Vfs vfs;
    MountOrFail(vfs, std::move(source), 0);

    CHECK(ContentOf(vfs, "real.bin") == "real");
    CHECK(ReasonOf(vfs, "Linked/secret.bin") == "the file Linked/secret.bin does not exist");
    CHECK(ReasonOf(vfs, "Linked") == "the file Linked does not exist");
}

TEST_CASE("a file made after the folder was opened appears only in a folder opened again") {
    const std::filesystem::path folder = FreshFolder("later");
    WriteFile(folder / "first.bin", "first");
    Vfs before;
    MountOrFail(before, OpenFolder(folder), 0);
    WriteFile(folder / "later.bin", "later");

    CHECK(ReasonOf(before, "later.bin") == "the file later.bin does not exist");
    Vfs after;
    MountOrFail(after, OpenFolder(folder), 0);
    CHECK(ContentOf(after, "later.bin") == "later");
}

TEST_CASE("a file larger than the limit is refused before its content is read") {
    const std::filesystem::path folder = FreshFolder("limit");
    WriteFile(folder / "ten.bin", "0123456789");
    Vfs vfs;
    MountOrFail(vfs, OpenFolder(folder), 0);

    CHECK(TextOf(vfs.Read("ten.bin", 10).value()) == "0123456789");
    const auto refused = vfs.Read("ten.bin", 9);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().message.starts_with("the file "));
    CHECK(refused.error().message.ends_with("ten.bin has 10 bytes, more than the limit of 9"));
}

TEST_CASE("a folder that does not exist, or with more entries than allowed, is not opened") {
    const std::filesystem::path folder = FreshFolder("open");
    const auto missing = FolderSource::Open(folder / "missing");
    REQUIRE_FALSE(missing.has_value());
    CHECK(missing.error().message == "it does not exist");

    WriteFile(folder / "a.bin", "a");
    WriteFile(folder / "b" / "c.bin", "c");
    CHECK(FolderSource::Open(folder, 3).has_value());
    const auto tooMany = FolderSource::Open(folder, 2);
    REQUIRE_FALSE(tooMany.has_value());
    CHECK(tooMany.error().message == "it has more than 2 entries, counting those of the folders inside");
}
