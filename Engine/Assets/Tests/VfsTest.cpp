// The virtual file system (CA-06 of slice 4): a file found without telling apart the case of the ASCII
// letters, the mount with the larger priority winning, a name that does not exist refused with the name, a
// refused name refused before any reading, and nothing outside the mounted folder read.
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <ios>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Nexum/Assets/FolderSource.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/TestSupport/OutputFolder.hpp"

using nexum::assets::FolderSource;
using nexum::assets::Vfs;
using nexum::assets::VfsSource;

namespace {

constexpr std::size_t kLimit = 1024;

// A source of the test: each file holds the mark of the source, a colon and the name of the file. It counts
// its reads, so a test proves that nothing was read.
class TestSource final : public VfsSource {
public:
    TestSource(std::string mark, std::vector<std::string> files, std::size_t& reads)
        : m_mark(std::move(mark)), m_files(std::move(files)), m_reads(reads) {}

    [[nodiscard]] std::span<const std::string> Files() const override { return m_files; }

    [[nodiscard]] nexum::core::Result<std::vector<std::byte>> Read(std::size_t index,
                                                                   std::size_t limit) const override {
        ++m_reads;
        const std::string content = m_mark + ":" + m_files.at(index);
        if (content.size() > limit) {
            return nexum::core::MakeError("the test file is larger than the limit");
        }
        const auto bytes = std::as_bytes(std::span(content));
        return std::vector<std::byte>(bytes.begin(), bytes.end());
    }

private:
    std::string m_mark;
    std::vector<std::string> m_files;
    std::size_t& m_reads;
};

std::unique_ptr<VfsSource> Source(std::string mark, std::vector<std::string> files, std::size_t& reads) {
    return std::make_unique<TestSource>(std::move(mark), std::move(files), reads);
}

// The text, whatever the code page of the compiler.
std::string Utf8(std::u8string_view text) {
    std::string converted;
    for (const char8_t unit : text) {
        converted.push_back(static_cast<char>(unit));
    }
    return converted;
}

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

std::string MountReason(Vfs& vfs, std::unique_ptr<VfsSource> source, std::int32_t priority) {
    const auto mounted = vfs.Mount(std::move(source), priority);
    REQUIRE_FALSE(mounted.has_value());
    return mounted.error().message;
}

// A folder of its own inside the build folder of the tests, emptied at the start of each test.
std::filesystem::path FreshFolder(const char* name) {
    return nexum::test_support::FreshFolder("vfs_test_output", name);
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

TEST_CASE("[0004-CA-06] only the ASCII letters lose their case: the other bytes must be the same") {
    std::size_t reads = 0;
    const std::string stored = Utf8(u8"Água/Ñ.bin");
    Vfs vfs;
    MountOrFail(vfs, Source("one", {stored}, reads), 0);

    CHECK(ContentOf(vfs, Utf8(u8"Água/Ñ.BIN")) == "one:" + stored);
    const std::string smallAccents = Utf8(u8"água/ñ.bin");
    CHECK(ReasonOf(vfs, smallAccents) == "the file " + smallAccents + " does not exist");
}

TEST_CASE("[0004-CA-06] of two mounts with the same name, the larger priority wins, whatever the order") {
    std::size_t reads = 0;
    const auto check = [](const Vfs& vfs) {
        CHECK(ContentOf(vfs, "a.bin") == "high:A.BIN");
        CHECK(ContentOf(vfs, "only-low.bin") == "low:only-low.bin");
        CHECK(ContentOf(vfs, "only-high.bin") == "high:only-high.bin");
    };

    Vfs lowFirst;
    MountOrFail(lowFirst, Source("low", {"a.bin", "only-low.bin"}, reads), -3);
    MountOrFail(lowFirst, Source("high", {"A.BIN", "only-high.bin"}, reads), 2);
    check(lowFirst);

    Vfs highFirst;
    MountOrFail(highFirst, Source("high", {"A.BIN", "only-high.bin"}, reads), 2);
    MountOrFail(highFirst, Source("low", {"a.bin", "only-low.bin"}, reads), -3);
    check(highFirst);
}

TEST_CASE("a priority that is already mounted is refused, and nothing of the source is mounted") {
    std::size_t reads = 0;
    Vfs vfs;
    MountOrFail(vfs, Source("first", {"a.bin"}, reads), 7);

    CHECK(MountReason(vfs, Source("second", {"a.bin", "b.bin"}, reads), 7) ==
          "the priority 7 is already mounted");
    CHECK(ContentOf(vfs, "a.bin") == "first:a.bin");
    CHECK(ReasonOf(vfs, "b.bin") == "the file b.bin does not exist");
}

TEST_CASE("[0004-CA-06] a name that no mount has is refused with the name") {
    std::size_t reads = 0;
    Vfs empty;
    CHECK(ReasonOf(empty, "models/monster/monster01.nxmodel") ==
          "the file models/monster/monster01.nxmodel does not exist");

    Vfs vfs;
    MountOrFail(vfs, Source("one", {"models/a.nxmodel"}, reads), 0);
    CHECK(ReasonOf(vfs, "models/b.nxmodel") == "the file models/b.nxmodel does not exist");
    CHECK(ReasonOf(vfs, "models") == "the file models does not exist");
    CHECK(reads == 0);
}

TEST_CASE("[0004-CA-06] a refused name is refused before any reading, with the reason") {
    std::size_t reads = 0;
    Vfs vfs;
    MountOrFail(vfs, Source("one", {"a/b.bin", "b.bin"}, reads), 0);

    CHECK(ReasonOf(vfs, "") == "the name is empty");
    CHECK(ReasonOf(vfs, "a\\b.bin") == "the name a\\b.bin has the character \\ at its byte 1");
    CHECK(ReasonOf(vfs, "c:/b.bin") == "the name c:/b.bin has the character : at its byte 1");
    CHECK(ReasonOf(vfs, "/b.bin") == "the name /b.bin has an empty part at its byte 0");
    CHECK(ReasonOf(vfs, "a//b.bin") == "the name a//b.bin has an empty part at its byte 2");
    CHECK(ReasonOf(vfs, "a/") == "the name a/ has an empty part at its byte 2");
    CHECK(ReasonOf(vfs, "./b.bin") == "the name ./b.bin has the part . at its byte 0");
    CHECK(ReasonOf(vfs, "a/./b.bin") == "the name a/./b.bin has the part . at its byte 2");
    CHECK(ReasonOf(vfs, "..") == "the name .. has the part .. at its byte 0");
    CHECK(ReasonOf(vfs, "a/../b.bin") == "the name a/../b.bin has the part .. at its byte 2");
    // A name that is not text is never written in the reason.
    CHECK(ReasonOf(vfs, std::string("a\x01.bin")) == "the name has a control character at its byte 1");
    CHECK(ReasonOf(vfs, std::string("a\xFF.bin")) == "the name is not UTF-8 at its byte 1");
    CHECK(ReasonOf(vfs, std::string(4097, 'a')) == "the name has 4097 bytes, more than 4096");
    CHECK(reads == 0);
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

TEST_CASE("a source with two names that are the same apart from the case is refused, with both names") {
    std::size_t reads = 0;
    Vfs vfs;
    MountOrFail(vfs, Source("first", {"kept.bin"}, reads), 0);

    CHECK(MountReason(vfs, Source("second", {"Models/A.bin", "b.bin", "models/a.BIN"}, reads), 1) ==
          "the names Models/A.bin and models/a.BIN are the same apart from the case of the ASCII letters");
    CHECK(ContentOf(vfs, "kept.bin") == "first:kept.bin");
    CHECK(ReasonOf(vfs, "b.bin") == "the file b.bin does not exist");
}

TEST_CASE("a source with a name that the VFS refuses is not mounted") {
    std::size_t reads = 0;
    Vfs vfs;
    CHECK(MountReason(vfs, Source("one", {"ok.bin", "a:b.bin"}, reads), 0) ==
          "the name a:b.bin has the character : at its byte 1");
    CHECK(MountReason(vfs, Source("one", {"ok.bin", std::string("a\x01.bin")}, reads), 0) ==
          "the name has a control character at its byte 1");
    CHECK(ReasonOf(vfs, "ok.bin") == "the file ok.bin does not exist");
    CHECK(reads == 0);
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
