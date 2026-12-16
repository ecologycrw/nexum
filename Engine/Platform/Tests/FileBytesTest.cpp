#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <ios>
#include <span>
#include <string>
#include <vector>

#include "Nexum/Platform/FileBytes.hpp"
#include "Nexum/TestSupport/OutputFolder.hpp"
#include "Nexum/TestSupport/Utf8Path.hpp"

using nexum::platform::ReadFileBytes;
using nexum::platform::ReadFileStart;
using nexum::platform::ReplaceFileBytes;
using nexum::platform::WriteFileBytes;
using nexum::test_support::Utf8;

namespace {

// A folder of its own inside the build folder of the tests, emptied at the start of each test.
std::filesystem::path FreshFolder(const char* name) {
    return nexum::test_support::FreshFolder("file_bytes_test_output", name);
}

// Every value of a byte, in order, so a byte changed on the way, such as a line end turned into two bytes or
// a zero that ends a text, shows.
std::array<std::byte, 256> EveryByte() {
    std::array<std::byte, 256> bytes{};
    for (std::size_t index = 0; index < bytes.size(); ++index) {
        bytes.at(index) = static_cast<std::byte>(index);
    }
    return bytes;
}

// The new file that ReplaceFileBytes writes next to `file`.
std::filesystem::path NewFileOf(const std::filesystem::path& file) {
    std::filesystem::path fresh = file;
    fresh += ".new";
    return fresh;
}

// Writes the file with the C++ library, outside the code under test.
void WriteWithTheLibrary(const std::filesystem::path& file, std::size_t size) {
    std::ofstream output(file, std::ios::binary);
    for (std::size_t index = 0; index < size; ++index) {
        output.put(static_cast<char>('a' + (index % 26)));
    }
}

} // namespace

TEST_CASE("[0002-CA-03] a file is read whole, with every byte as it is on the disk") {
    const std::filesystem::path file = FreshFolder("every_byte") / "bytes.bin";
    const std::array<std::byte, 256> written = EveryByte();
    {
        std::ofstream output(file, std::ios::binary);
        for (const std::byte byte : written) {
            output.put(static_cast<char>(byte));
        }
    }

    const auto read = ReadFileBytes(file, written.size());
    REQUIRE_MESSAGE(read.has_value(), (read ? "" : read.error().message));
    CHECK(std::ranges::equal(*read, written));
}

TEST_CASE("[0002-CA-04] written bytes are read back exactly") {
    const std::filesystem::path file = FreshFolder("round_trip") / "bytes.bin";
    const std::array<std::byte, 256> written = EveryByte();

    const auto saved = WriteFileBytes(file, written);
    REQUIRE_MESSAGE(saved.has_value(), (saved ? "" : saved.error().message));
    CHECK(std::filesystem::file_size(file) == written.size());
    const auto read = ReadFileBytes(file, written.size());
    REQUIRE_MESSAGE(read.has_value(), (read ? "" : read.error().message));
    CHECK(std::ranges::equal(*read, written));
}

TEST_CASE("[0002-CA-03] a file larger than the limit is refused, and one of exactly the limit is read") {
    const std::filesystem::path folder = FreshFolder("limit");
    WriteWithTheLibrary(folder / "seventeen.bin", 17);
    WriteWithTheLibrary(folder / "sixteen.bin", 16);

    const auto refused = ReadFileBytes(folder / "seventeen.bin", 16);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().message ==
          "the file " + Utf8(folder / "seventeen.bin") + " has 17 bytes, more than the limit of 16");

    const auto read = ReadFileBytes(folder / "sixteen.bin", 16);
    REQUIRE_MESSAGE(read.has_value(), (read ? "" : read.error().message));
    CHECK(read->size() == 16);
}

TEST_CASE("[0003-CA-11] the start of a file is read, and a file shorter than it is read whole") {
    const std::filesystem::path file = FreshFolder("start") / "bytes.bin";
    const std::array<std::byte, 256> written = EveryByte();
    REQUIRE(WriteFileBytes(file, written).has_value());

    const auto start = ReadFileStart(file, 10);
    REQUIRE_MESSAGE(start.has_value(), (start ? "" : start.error().message));
    CHECK(std::ranges::equal(*start, std::span(written).first(10)));

    const auto whole = ReadFileStart(file, 1000);
    REQUIRE_MESSAGE(whole.has_value(), (whole ? "" : whole.error().message));
    CHECK(std::ranges::equal(*whole, written));

    const auto none = ReadFileStart(file, 0);
    REQUIRE_MESSAGE(none.has_value(), (none ? "" : none.error().message));
    CHECK(none->empty());
}

TEST_CASE("[0003-CA-11] reading the start of a file that does not exist gives an error with its path") {
    const std::filesystem::path file = FreshFolder("missing_start") / "nothing.bin";
    const auto read = ReadFileStart(file, 16);
    REQUIRE_FALSE(read.has_value());
    MESSAGE(read.error().message);
    CHECK(read.error().message.starts_with("could not read the file " + Utf8(file) + ": "));
}

TEST_CASE("an empty file is read as no bytes, even with a limit of zero") {
    const std::filesystem::path file = FreshFolder("empty") / "empty.bin";
    REQUIRE(WriteFileBytes(file, std::span<const std::byte>{}).has_value());
    CHECK(std::filesystem::file_size(file) == 0);

    const auto read = ReadFileBytes(file, 0);
    REQUIRE_MESSAGE(read.has_value(), (read ? "" : read.error().message));
    CHECK(read->empty());
}

TEST_CASE("reading a file that does not exist gives an error with its path") {
    const std::filesystem::path file = FreshFolder("missing") / "nothing.bin";
    const auto read = ReadFileBytes(file, 1024);
    REQUIRE_FALSE(read.has_value());
    MESSAGE(read.error().message);
    CHECK(read.error().message.starts_with("could not read the file " + Utf8(file) + ": "));
}

TEST_CASE("[0002-CA-04] writing a file replaces the whole of what was there") {
    const std::filesystem::path file = FreshFolder("replace") / "bytes.bin";
    REQUIRE(WriteFileBytes(file, EveryByte()).has_value());
    const std::array<std::byte, 3> second{std::byte{7}, std::byte{8}, std::byte{9}};
    REQUIRE(WriteFileBytes(file, second).has_value());

    const auto read = ReadFileBytes(file, 1024);
    REQUIRE_MESSAGE(read.has_value(), (read ? "" : read.error().message));
    CHECK(std::ranges::equal(*read, second));
}

TEST_CASE("[0002-CA-04] writing into a folder that does not exist gives an error with its path") {
    const std::filesystem::path file = FreshFolder("no_folder") / "missing" / "bytes.bin";
    const auto saved = WriteFileBytes(file, EveryByte());
    REQUIRE_FALSE(saved.has_value());
    MESSAGE(saved.error().message);
    CHECK(saved.error().message.starts_with("could not write the file " + Utf8(file) + ": "));
    CHECK_FALSE(std::filesystem::exists(file));
}

TEST_CASE("a file whose name has letters outside ASCII is written and read") {
    const std::filesystem::path file = FreshFolder("utf8") / std::filesystem::path(u8"gravação-ñ-日本.bin");
    const std::array<std::byte, 2> written{std::byte{1}, std::byte{2}};

    const auto saved = WriteFileBytes(file, written);
    REQUIRE_MESSAGE(saved.has_value(), (saved ? "" : saved.error().message));
    CHECK(std::filesystem::exists(file));
    const auto read = ReadFileBytes(file, written.size());
    REQUIRE_MESSAGE(read.has_value(), (read ? "" : read.error().message));
    CHECK(std::ranges::equal(*read, written));
}

TEST_CASE("[0005-CA-08] replacing a file writes a new file next to it, which takes the place of the file") {
    const std::filesystem::path file = FreshFolder("replace_through_new") / "bytes.bin";
    // A file that is not there yet is created the same way.
    REQUIRE(ReplaceFileBytes(file, EveryByte()).has_value());
    CHECK_FALSE(std::filesystem::exists(NewFileOf(file)));
    const std::array<std::byte, 3> second{std::byte{7}, std::byte{8}, std::byte{9}};
    const auto replaced = ReplaceFileBytes(file, second);
    REQUIRE_MESSAGE(replaced.has_value(), (replaced ? "" : replaced.error().message));

    const auto read = ReadFileBytes(file, 1024);
    REQUIRE_MESSAGE(read.has_value(), (read ? "" : read.error().message));
    CHECK(std::ranges::equal(*read, second));
    CHECK_FALSE(std::filesystem::exists(NewFileOf(file)));
}

TEST_CASE(
    "[0005-CA-08] a new file that an interruption left next to the file is replaced at the next writing") {
    const std::filesystem::path file = FreshFolder("left_new_file") / "bytes.bin";
    WriteWithTheLibrary(file, 10);
    WriteWithTheLibrary(NewFileOf(file), 5000);

    const auto replaced = ReplaceFileBytes(file, EveryByte());
    REQUIRE_MESSAGE(replaced.has_value(), (replaced ? "" : replaced.error().message));
    const auto read = ReadFileBytes(file, 1024);
    REQUIRE_MESSAGE(read.has_value(), (read ? "" : read.error().message));
    CHECK(std::ranges::equal(*read, EveryByte()));
    CHECK_FALSE(std::filesystem::exists(NewFileOf(file)));
}

TEST_CASE(
    "[0005-CA-08] a new file that cannot take the place of the file is removed, and the place stays as it "
    "was") {
    // A folder with a file inside is in the place of the file: the new file cannot take it on any system.
    const std::filesystem::path file = FreshFolder("place_taken") / "bytes.bin";
    std::filesystem::create_directories(file);
    WriteWithTheLibrary(file / "inside.txt", 3);

    const auto replaced = ReplaceFileBytes(file, EveryByte());
    REQUIRE_FALSE(replaced.has_value());
    MESSAGE(replaced.error().message);
    CHECK(replaced.error().message.starts_with("could not put the file " + Utf8(NewFileOf(file)) +
                                               " in the place of " + Utf8(file) + ": "));
    CHECK(std::filesystem::is_directory(file));
    CHECK(std::filesystem::exists(file / "inside.txt"));
    CHECK_FALSE(std::filesystem::exists(NewFileOf(file)));
}

TEST_CASE(
    "[0005-CA-08] replacing a file in a folder that does not exist gives an error with the path of the new "
    "file") {
    const std::filesystem::path file = FreshFolder("replace_no_folder") / "missing" / "bytes.bin";
    const auto replaced = ReplaceFileBytes(file, EveryByte());
    REQUIRE_FALSE(replaced.has_value());
    MESSAGE(replaced.error().message);
    CHECK(replaced.error().message.starts_with("could not write the file " + Utf8(NewFileOf(file)) + ": "));
    CHECK_FALSE(std::filesystem::exists(file));
    CHECK_FALSE(std::filesystem::exists(NewFileOf(file)));
}
