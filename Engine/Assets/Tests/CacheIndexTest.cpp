// The index of the cache (cache.nxindex), version 1 (CA-11 of slice 3): the bytes of a small index, fixed by
// hand from the layout of the plan of slice 3 ("O índice (cache.nxindex), versão 1") and checked against a
// count made apart in Python; the way back; each refusal of the reading with its exact reason, the protection
// of the paths among them; and the writer, which refuses the same indices with the same reasons.
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace {

using Bytes = std::vector<std::byte>;
using nexum::assets::CacheCount;
using nexum::assets::CacheEntry;
using nexum::assets::CacheIndex;
using nexum::assets::CacheOutcome;
using nexum::assets::CacheResultKind;
using nexum::assets::CheckCachePath;
using nexum::assets::kLargestCacheIndex;
using nexum::assets::ParseCacheIndex;
using nexum::assets::WriteCacheIndex;

[[nodiscard]] Bytes Make(std::initializer_list<std::uint8_t> values) {
    Bytes bytes;
    for (const std::uint8_t value : values) {
        bytes.push_back(std::byte{value});
    }
    return bytes;
}

[[nodiscard]] nexum::core::Sha256Digest Sha256Of(std::string_view text) {
    return nexum::core::Sha256Of(std::as_bytes(std::span(text)));
}

// An entry with this source and outcome, a SHA-256 of zeros and nothing else. The other fields are set one by
// one: GCC and Clang refuse a designated initializer that leaves fields out (-Wmissing-field-initializers).
[[nodiscard]] CacheEntry Entry(std::string source, std::uint64_t size, CacheOutcome outcome) {
    CacheEntry entry;
    entry.source = std::move(source);
    entry.sourceSize = size;
    entry.outcome = outcome;
    return entry;
}

// The entry `entry` with a result of this kind, path and size.
[[nodiscard]] CacheEntry WithResult(CacheEntry entry, CacheResultKind kind, std::string result,
                                    std::uint64_t size) {
    entry.resultKind = kind;
    entry.result = std::move(result);
    entry.resultSize = size;
    return entry;
}

// The entry `entry` with these messages.
[[nodiscard]] CacheEntry WithMessages(CacheEntry entry, std::vector<std::string> messages) {
    entry.messages = std::move(messages);
    return entry;
}

// A small index of the engine's own: a model with two counts and a message, a file of another content, a
// texture, a source that failed and one that a rule refused, in the order of the bytes of their paths.
[[nodiscard]] CacheIndex SmallIndex() {
    CacheEntry rock = WithResult(Entry("A/rock", 4'294'967'396U, CacheOutcome::Converted),
                                 CacheResultKind::Model, "m/a/rock", 340);
    rock.sourceHash = Sha256Of("abc");
    rock.counts = {CacheCount{.name = "bones", .value = 3}, CacheCount{.name = "meshes", .value = 1}};
    rock.messages = {"warn"};
    CacheEntry sky =
        WithResult(Entry("B/sky", 24, CacheOutcome::Converted), CacheResultKind::Texture, "t/b/sky", 332);
    sky.sourceHash = Sha256Of("");

    CacheIndex index;
    index.conversionVersion = 3;
    index.entries = {
        rock,
        Entry("B/old", 7, CacheOutcome::OtherContent),
        sky,
        WithMessages(Entry("C/bad", 3, CacheOutcome::Failed), {"cut"}),
        WithMessages(Entry("C/big", 70'000, CacheOutcome::Refused), {"big"}),
    };
    return index;
}

// Where the fields of SmallIndexBytes are, for the refusals. A text "At" is where its size starts, and a text
// "TextAt" where its bytes start.
constexpr std::size_t kFormatVersionAt = 8;
constexpr std::size_t kReservedAt = 10;
constexpr std::size_t kEntryCountAt = 16;
constexpr std::size_t kSource0At = 20;
constexpr std::size_t kSource0TextAt = 22; // "A/rock"
constexpr std::size_t kOutcome0At = 68;
constexpr std::size_t kKind0At = 69;
constexpr std::size_t kCountNumber0At = 88;
constexpr std::size_t kCount0TextAt = 91; // "bones"
constexpr std::size_t kCount1At = 104;
constexpr std::size_t kCount1TextAt = 105; // "meshes"
constexpr std::size_t kMessageNumber0At = 119;
constexpr std::size_t kMessage0TextAt = 123; // "warn"
constexpr std::size_t kSource1TextAt = 129;  // "B/old"
constexpr std::size_t kKind1At = 175;
constexpr std::size_t kResult1At = 176;
constexpr std::size_t kResultSize1At = 178;
constexpr std::size_t kSource2TextAt = 192; // "B/sky"
constexpr std::size_t kResult2At = 239;
constexpr std::size_t kResult2TextAt = 241; // "t/b/sky"
constexpr std::size_t kSmallIndexSize = 396;

// SmallIndex, byte by byte: the header, and the entries at the bytes 20, 127, 190, 260 and 328, 396 bytes in
// all. The source path of the first entry starts at 22.
[[nodiscard]] Bytes SmallIndexBytes() {
    return Make({
        0x4E,
        0x58,
        0x43,
        0x41,
        0x43,
        0x48,
        0x45,
        0x1A, // NXCACHE and 1A
        0x01,
        0x00, // format version 1
        0x00,
        0x00, // reserved
        0x03,
        0x00,
        0x00,
        0x00, // conversion version 3
        0x05,
        0x00,
        0x00,
        0x00, // 5 entries

        0x06,
        0x00,
        0x41,
        0x2F,
        0x72,
        0x6F,
        0x63,
        0x6B, // entry 0: "A/rock"
        0x64,
        0x00,
        0x00,
        0x00,
        0x01,
        0x00,
        0x00,
        0x00, // 4294967396 bytes
        0xBA,
        0x78,
        0x16,
        0xBF,
        0x8F,
        0x01,
        0xCF,
        0xEA, // the SHA-256 of "abc" (FIPS 180-4)
        0x41,
        0x41,
        0x40,
        0xDE,
        0x5D,
        0xAE,
        0x22,
        0x23, //
        0xB0,
        0x03,
        0x61,
        0xA3,
        0x96,
        0x17,
        0x7A,
        0x9C, //
        0xB4,
        0x10,
        0xFF,
        0x61,
        0xF2,
        0x00,
        0x15,
        0xAD, //
        0x01,
        0x01, // converted, a model
        0x08,
        0x00,
        0x6D,
        0x2F,
        0x61,
        0x2F,
        0x72,
        0x6F, // "m/a/rock"
        0x63,
        0x6B, //
        0x54,
        0x01,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00, // 340 bytes
        0x02,
        0x00, // 2 counts
        0x05,
        0x62,
        0x6F,
        0x6E,
        0x65,
        0x73, // "bones"
        0x03,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00, // 3
        0x06,
        0x6D,
        0x65,
        0x73,
        0x68,
        0x65,
        0x73, // "meshes"
        0x01,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00, // 1
        0x01,
        0x00, // 1 message
        0x04,
        0x00,
        0x77,
        0x61,
        0x72,
        0x6E, // "warn"

        0x05,
        0x00,
        0x42,
        0x2F,
        0x6F,
        0x6C,
        0x64, // entry 1: "B/old"
        0x07,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00, // 7 bytes
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00, // a SHA-256 of zeros
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00, //
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00, //
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00, //
        0x02,
        0x00, // another content, no result
        0x00,
        0x00, // no result path
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00, // 0 bytes
        0x00,
        0x00,
        0x00,
        0x00, // no count, no message

        0x05,
        0x00,
        0x42,
        0x2F,
        0x73,
        0x6B,
        0x79, // entry 2: "B/sky"
        0x18,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00, // 24 bytes
        // The SHA-256 of nothing (FIPS 180-4). Its third byte is in binary, an exception of the terms check:
        // its hexadecimal form is a term of the red line (INV-03, P-0031).
        0xE3,
        0xB0,
        0b1100'0100,
        0x42,
        0x98,
        0xFC,
        0x1C,
        0x14, //
        0x9A,
        0xFB,
        0xF4,
        0xC8,
        0x99,
        0x6F,
        0xB9,
        0x24, //
        0x27,
        0xAE,
        0x41,
        0xE4,
        0x64,
        0x9B,
        0x93,
        0x4C, //
        0xA4,
        0x95,
        0x99,
        0x1B,
        0x78,
        0x52,
        0xB8,
        0x55, //
        0x01,
        0x02, // converted, a texture
        0x07,
        0x00,
        0x74,
        0x2F,
        0x62,
        0x2F,
        0x73,
        0x6B, // "t/b/sky"
        0x79, //
        0x4C,
        0x01,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00, // 332 bytes
        0x00,
        0x00,
        0x00,
        0x00, // no count, no message

        0x05,
        0x00,
        0x43,
        0x2F,
        0x62,
        0x61,
        0x64, // entry 3: "C/bad"
        0x03,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00, // 3 bytes
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00, // a SHA-256 of zeros
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00, //
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00, //
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00, //
        0x04,
        0x00, // failed, no result
        0x00,
        0x00, // no result path
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00, // 0 bytes
        0x00,
        0x00, // no count
        0x01,
        0x00,
        0x03,
        0x00,
        0x63,
        0x75,
        0x74, // 1 message: "cut"

        0x05,
        0x00,
        0x43,
        0x2F,
        0x62,
        0x69,
        0x67, // entry 4: "C/big"
        0x70,
        0x11,
        0x01,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00, // 70000 bytes
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00, // a SHA-256 of zeros
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00, //
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00, //
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00, //
        0x03,
        0x00, // refused by a rule, no result
        0x00,
        0x00, // no result path
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00, // 0 bytes
        0x00,
        0x00, // no count
        0x01,
        0x00,
        0x03,
        0x00,
        0x62,
        0x69,
        0x67, // 1 message: "big"
    });
}

// SmallIndexBytes with other bytes from `at` on.
[[nodiscard]] Bytes Patched(std::size_t at, std::initializer_list<std::uint8_t> values) {
    Bytes bytes = SmallIndexBytes();
    for (const std::uint8_t value : values) {
        bytes.at(at++) = std::byte{value};
    }
    return bytes;
}

// SmallIndexBytes with the `count` bytes from `at` on replaced by `values`, which may be more or fewer.
[[nodiscard]] Bytes Replaced(std::size_t at, std::size_t count, std::initializer_list<std::uint8_t> values) {
    Bytes bytes = SmallIndexBytes();
    const auto first = bytes.begin() + static_cast<std::ptrdiff_t>(at);
    bytes.erase(first, first + static_cast<std::ptrdiff_t>(count));
    const Bytes more = Make(values);
    bytes.insert(bytes.begin() + static_cast<std::ptrdiff_t>(at), more.begin(), more.end());
    return bytes;
}

// The reason the reading gives.
[[nodiscard]] std::string Refusal(const Bytes& bytes) {
    const auto read = ParseCacheIndex(bytes);
    REQUIRE_FALSE(read.has_value());
    return read.error().message;
}

// The reason the writing gives.
[[nodiscard]] std::string WriteRefusal(const CacheIndex& index) {
    const auto written = WriteCacheIndex(index);
    REQUIRE_FALSE(written.has_value());
    return written.error().message;
}

// The reason CheckCachePath gives.
[[nodiscard]] std::string PathRefusal(std::string_view path) {
    const auto checked = CheckCachePath(path, "the path");
    REQUIRE_FALSE(checked.has_value());
    return checked.error().message;
}

// The index goes to bytes and back unchanged, and the bytes read back write the same bytes again.
void CheckWayBack(const CacheIndex& index) {
    const auto written = WriteCacheIndex(index);
    REQUIRE(written.has_value());
    const auto read = ParseCacheIndex(*written);
    REQUIRE(read.has_value());
    CHECK(*read == index);
    const auto again = WriteCacheIndex(*read);
    REQUIRE(again.has_value());
    CHECK(*again == *written);
}

// An entry that failed, with this source path and nothing else.
[[nodiscard]] CacheEntry Failed(std::string source) {
    return Entry(std::move(source), 0, CacheOutcome::Failed);
}

// An entry converted into a model at this result path.
[[nodiscard]] CacheEntry Converted(std::string source, std::string result) {
    return WithResult(Entry(std::move(source), 0, CacheOutcome::Converted), CacheResultKind::Model,
                      std::move(result), 0);
}

} // namespace

TEST_CASE("[0003-CA-11] a small index gives these exact bytes") {
    const auto written = WriteCacheIndex(SmallIndex());
    REQUIRE(written.has_value());
    CHECK(written->size() == kSmallIndexSize);
    CHECK(*written == SmallIndexBytes());
}

TEST_CASE("[0003-CA-11] the bytes of the small index read back as the same index") {
    const auto read = ParseCacheIndex(SmallIndexBytes());
    REQUIRE(read.has_value());
    CHECK(*read == SmallIndex());
    const auto again = WriteCacheIndex(*read);
    REQUIRE(again.has_value());
    CHECK(*again == SmallIndexBytes());
}

TEST_CASE("[0003-CA-11] an empty index has only the header") {
    const auto written = WriteCacheIndex(CacheIndex{});
    REQUIRE(written.has_value());
    CHECK(*written == Make({0x4E, 0x58, 0x43, 0x41, 0x43, 0x48, 0x45, 0x1A, 0x01, 0x00,
                            0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}));
    CheckWayBack(CacheIndex{});
}

TEST_CASE("[0003-CA-11] the way back keeps what the format allows") {
    SUBCASE("paths in UTF-8, up to 4096 bytes, after the paths in ASCII") {
        CacheIndex index;
        // "mão/€", "ã" and an emoji: characters of 2, 3 and 4 bytes. Their first bytes are counted without a
        // sign, so they come after every byte of ASCII.
        index.entries = {Failed("m\xC3\xA3o/\xE2\x82\xAC"), Failed(std::string(4096, 'z')),
                         Failed("\xC3\xA3"), Failed("\xF0\x9F\x98\x80")};
        CheckWayBack(index);
    }
    SUBCASE("capitals before small letters, and a path that starts another one") {
        CacheIndex index;
        index.entries = {Failed("B"), Failed("B/a"), Failed("a"), Failed("a.b")};
        CheckWayBack(index);
    }
    SUBCASE("parts that only start or end with dots") {
        CacheIndex index;
        index.entries = {Converted(".hidden/a..b/...", "c./..d")};
        CheckWayBack(index);
    }
    SUBCASE("the largest numbers, an empty count name and texts at their longest") {
        CacheIndex index;
        index.conversionVersion = 0xFFFF'FFFFU;
        CacheEntry entry = Converted("a", "b");
        entry.sourceSize = 0xFFFF'FFFF'FFFF'FFFFU;
        entry.resultSize = 0xFFFF'FFFF'FFFF'FFFFU;
        entry.resultKind = CacheResultKind::Texture;
        entry.counts = {CacheCount{.name = "", .value = 0xFFFF'FFFF'FFFF'FFFFU},
                        CacheCount{.name = std::string(255, 'c'), .value = 0}};
        entry.messages = {"", std::string(4096, 'm'), "a repeated message", "a repeated message"};
        index.entries = {entry};
        CheckWayBack(index);
    }
    SUBCASE("two entries with the same name and different results") {
        CacheIndex index;
        index.entries = {Converted("a/rock.x", "m/a/rock"), Converted("a/rock.y", "m/a/rock.y")};
        CheckWayBack(index);
    }
}

TEST_CASE("[0003-CA-11] a path of the index is relative and stays inside its folder") {
    for (const char* path : {"a", "models/a/b.nxmodel", "textures/x/y.jpg.ktx2", "a b/c-d_e", ".a/b.",
                             "..a/a..", "m\xC3\xA3o"}) {
        CAPTURE(path);
        CHECK(CheckCachePath(path, "the path").has_value());
    }
    CHECK(PathRefusal("") == "the path is empty");
    CHECK(PathRefusal("/a") == "the path has an empty part at its byte 0");
    CHECK(PathRefusal("//server/a") == "the path has an empty part at its byte 0");
    CHECK(PathRefusal("a/") == "the path has an empty part at its byte 2");
    CHECK(PathRefusal("a//b") == "the path has an empty part at its byte 2");
    CHECK(PathRefusal(".") == "the path has the part . at its byte 0");
    CHECK(PathRefusal("..") == "the path has the part .. at its byte 0");
    CHECK(PathRefusal("../a") == "the path has the part .. at its byte 0");
    CHECK(PathRefusal("a/./b") == "the path has the part . at its byte 2");
    CHECK(PathRefusal("a/b/..") == "the path has the part .. at its byte 4");
    CHECK(PathRefusal("a\\b") == "the path has the character \\ at its byte 1");
    CHECK(PathRefusal("..\\a") == "the path has the character \\ at its byte 2");
    CHECK(PathRefusal("C:/a") == "the path has the character : at its byte 1");
    CHECK(PathRefusal("a/b:c") == "the path has the character : at its byte 3");
    CHECK(PathRefusal("a\tb") == "the path has a control character at its byte 1");
    CHECK(PathRefusal("a\xFF") == "the path is not UTF-8 at its byte 1");
    CHECK(PathRefusal(std::string(4097, 'a')) == "the path has 4097 bytes, more than 4096");
}

TEST_CASE("[0003-CA-11] the reading refuses a header outside the format, with the reason") {
    CHECK(Refusal(Bytes{}) == "the data does not start with the mark NXCACHE");
    CHECK(Refusal(Patched(0, {0x4F})) == "the data does not start with the mark NXCACHE");
    CHECK(Refusal(Patched(7, {0x0A})) == "the data does not start with the mark NXCACHE");
    CHECK(Refusal(Patched(kFormatVersionAt, {0x02})) ==
          "the format version 2 is unknown: this Nexum reads the version 1");
    CHECK(Refusal(Patched(kFormatVersionAt, {0x00})) ==
          "the format version 0 is unknown: this Nexum reads the version 1");
    CHECK(Refusal(Patched(kReservedAt, {0x00, 0x01})) == "the reserved field of the header is 256, not 0");
    Bytes cut = SmallIndexBytes();
    cut.resize(19);
    CHECK(Refusal(cut) ==
          "the data is cut in the entry count: 4 bytes from byte 16, but the data ends at byte 19");
    cut.resize(12);
    CHECK(Refusal(cut) ==
          "the data is cut in the conversion version: 4 bytes from byte 12, but the data ends at byte 12");
}

TEST_CASE("[0003-CA-11] the reading refuses an index larger than 64 MiB before it reads anything") {
    CHECK(Refusal(Bytes(kLargestCacheIndex + 1)) == "the index has 67108865 bytes, more than 67108864");
    // At the limit, the reading goes on to the mark.
    CHECK(Refusal(Bytes(kLargestCacheIndex)) == "the data does not start with the mark NXCACHE");
}

TEST_CASE("[0003-CA-11] the reading checks each count against the bytes that are left, with the reason") {
    CHECK(Refusal(Patched(kEntryCountAt, {0xFF, 0xFF, 0xFF, 0xFF})) ==
          "the data is cut in the entries: 4294967295 items of 58 bytes from byte 20, "
          "but the data ends at byte 396");
    CHECK(Refusal(Patched(kCountNumber0At, {0xFF, 0xFF})) ==
          "the data is cut in the counts of entry 0: 65535 items of 9 bytes from byte 90, "
          "but the data ends at byte 396");
    CHECK(Refusal(Patched(kMessageNumber0At, {0xFF, 0xFF})) ==
          "the data is cut in the messages of entry 0: 65535 items of 2 bytes from byte 121, "
          "but the data ends at byte 396");
    CHECK(Refusal(Patched(kSource0At, {0xFF, 0xFF})) ==
          "the data is cut in the source path of entry 0: 65535 bytes from byte 22, "
          "but the data ends at byte 396");
    // One entry more than the data holds, and one less.
    CHECK(Refusal(Patched(kEntryCountAt, {0x06})) ==
          "the data is cut in the source path of entry 5: 2 bytes from byte 396, "
          "but the data ends at byte 396");
    CHECK(Refusal(Patched(kEntryCountAt, {0x04})) == "the data has 68 bytes too many, from byte 328");
    Bytes cut = SmallIndexBytes();
    cut.resize(kSmallIndexSize - 1);
    CHECK(Refusal(cut) ==
          "the data is cut in message 0 of entry 4: 3 bytes from byte 393, but the data ends at byte 395");
    Bytes after = SmallIndexBytes();
    after.push_back(std::byte{0x00});
    CHECK(Refusal(after) == "the data has 1 byte too many, from byte 396");
}

TEST_CASE("[0003-CA-11] the reading refuses a path that would leave its folder, with the reason") {
    // The source path of entry 0 is "A/rock".
    constexpr std::size_t kSource = kSource0TextAt;
    CHECK(Refusal(Replaced(kSource0At, 8, {0x00, 0x00})) == "the source path of entry 0 is empty");
    CHECK(Refusal(Patched(kSource, {'/'})) == "the source path of entry 0 has an empty part at its byte 0");
    CHECK(Refusal(Patched(kSource + 2, {'/'})) ==
          "the source path of entry 0 has an empty part at its byte 2");
    CHECK(Refusal(Patched(kSource + 5, {'/'})) ==
          "the source path of entry 0 has an empty part at its byte 6");
    CHECK(Refusal(Patched(kSource, {'.', '.', '/'})) ==
          "the source path of entry 0 has the part .. at its byte 0");
    CHECK(Refusal(Patched(kSource + 3, {'/', '.', '.'})) ==
          "the source path of entry 0 has the part .. at its byte 4");
    CHECK(Refusal(Patched(kSource + 2, {'.', '/'})) ==
          "the source path of entry 0 has the part . at its byte 2");
    CHECK(Refusal(Patched(kSource + 1, {'\\'})) ==
          "the source path of entry 0 has the character \\ at its byte 1");
    CHECK(Refusal(Patched(kSource + 1, {':'})) ==
          "the source path of entry 0 has the character : at its byte 1");
    CHECK(Refusal(Patched(kSource + 2, {0x09})) ==
          "the source path of entry 0 has a control character at its byte 2");
    CHECK(Refusal(Patched(kSource + 2, {0xFF})) == "the source path of entry 0 is not UTF-8 at its byte 2");
    // The result path of entry 2 is "t/b/sky".
    CHECK(Refusal(Patched(kResult2TextAt, {'.', '.', '/'})) ==
          "the result path of entry 2 has the part .. at its byte 0");
    CHECK(Refusal(Patched(kResult2TextAt + 1, {'\\'})) ==
          "the result path of entry 2 has the character \\ at its byte 1");
    CHECK(Refusal(Replaced(kResult2At, 9, {0x00, 0x00})) == "the result path of entry 2 is empty");
}

TEST_CASE("[0003-CA-11] the reading refuses an outcome or a result outside the rules, with the reason") {
    CHECK(Refusal(Patched(kOutcome0At, {0x06})) == "entry 0 has the outcome 6, which is unknown");
    CHECK(Refusal(Patched(kOutcome0At, {0x00})) == "entry 0 has the outcome 0, which is unknown");
    CHECK(Refusal(Patched(kKind0At, {0x06})) == "entry 0 has the result kind 6, which is unknown");
    CHECK(Refusal(Patched(kKind0At, {0x00})) == "entry 0 is converted, but has no result");
    CHECK(Refusal(Patched(kOutcome0At, {0x04})) == "entry 0 is not converted, but has a result");
    CHECK(Refusal(Patched(kKind1At, {0x01})) == "entry 1 is not converted, but has a result");
    CHECK(Refusal(Patched(kResultSize1At, {0x01})) == "entry 1 has no result, but has a result size of 1");
    CHECK(Refusal(Replaced(kResult1At, 2, {0x01, 0x00, 'x'})) ==
          "entry 1 has no result, but has a result path");
}

TEST_CASE("[0003-CA-11] the reading refuses entries and counts out of order or repeated, with the reason") {
    // Entry 2 becomes "B/old", like entry 1.
    CHECK(Refusal(Patched(kSource2TextAt + 2, {'o', 'l', 'd'})) ==
          "entry 2 repeats the source path B/old of entry 1");
    // Entry 1 becomes "D/old", after entry 2.
    CHECK(Refusal(Patched(kSource1TextAt, {'D'})) ==
          "entry 2 has the source path B/sky after D/old, out of the order of the bytes");
    // Entry 0 becomes "a/rock": a small letter comes after every capital.
    CHECK(Refusal(Patched(kSource0TextAt, {'a'})) ==
          "entry 1 has the source path B/old after a/rock, out of the order of the bytes");
    // The result of entry 2 becomes the result of entry 0.
    CHECK(Refusal(Replaced(kResult2At, 9, {0x08, 0x00, 'm', '/', 'a', '/', 'r', 'o', 'c', 'k'})) ==
          "entries 0 and 2 have the same result path m/a/rock");
    // The second count becomes "aeshes", and then "bones".
    CHECK(Refusal(Patched(kCount1TextAt, {'a'})) ==
          "entry 0 has the count aeshes after the count bones, out of the order of the bytes");
    CHECK(Refusal(Replaced(kCount1At, 7, {0x05, 'b', 'o', 'n', 'e', 's'})) ==
          "entry 0 repeats the count bones");
}

TEST_CASE("[0003-CA-11] the reading refuses names and messages that are not UTF-8 or have a control "
          "character") {
    CHECK(Refusal(Patched(kCount0TextAt, {0x0A})) ==
          "the name of count 0 of entry 0 has a control character at its byte 0");
    CHECK(Refusal(Patched(kMessage0TextAt + 3, {0x7F})) ==
          "message 0 of entry 0 has a control character at its byte 3");
    CHECK(Refusal(Patched(kMessage0TextAt, {0xFF})) == "message 0 of entry 0 is not UTF-8 at its byte 0");

    // A message of 4097 bytes in the only entry, whose path is "a": the size of the message is at the bytes
    // 79 and 80, after the header (20 bytes) and the 59 bytes of the entry before its messages.
    constexpr std::size_t kMessageSizeAt = 79;
    CacheIndex index;
    CacheEntry entry = Failed("a");
    entry.messages = {std::string(4096, 'm')};
    index.entries = {entry};
    auto written = WriteCacheIndex(index);
    REQUIRE(written.has_value());
    Bytes longer = std::move(*written);
    REQUIRE(longer.at(kMessageSizeAt + 1) == std::byte{0x10});
    longer.at(kMessageSizeAt) = std::byte{0x01};
    longer.push_back(std::byte{'m'});
    CHECK(Refusal(longer) == "message 0 of entry 0 has 4097 bytes, more than 4096");
}

TEST_CASE("[0003-CA-11] the writing refuses an index outside the rules, with the reason") {
    CacheIndex index = SmallIndex();
    index.entries[0].source = "a/../b";
    CHECK(WriteRefusal(index) == "the source path of entry 0 has the part .. at its byte 2");
    index = SmallIndex();
    index.entries[2].result = "/t/b/sky";
    CHECK(WriteRefusal(index) == "the result path of entry 2 has an empty part at its byte 0");
    index = SmallIndex();
    index.entries[1].source = "";
    CHECK(WriteRefusal(index) == "the source path of entry 1 is empty");
    index = SmallIndex();
    index.entries[3].source = std::string(4097, 'C');
    CHECK(WriteRefusal(index) == "the source path of entry 3 has 4097 bytes, more than 4096");

    index = SmallIndex();
    index.entries[0].outcome = static_cast<CacheOutcome>(9);
    CHECK(WriteRefusal(index) == "entry 0 has the outcome 9, which is unknown");
    index = SmallIndex();
    index.entries[0].resultKind = static_cast<CacheResultKind>(7);
    CHECK(WriteRefusal(index) == "entry 0 has the result kind 7, which is unknown");
    index = SmallIndex();
    index.entries[2].resultKind = CacheResultKind::None;
    CHECK(WriteRefusal(index) == "entry 2 is converted, but has no result");
    index = SmallIndex();
    index.entries[3].resultKind = CacheResultKind::Texture;
    CHECK(WriteRefusal(index) == "entry 3 is not converted, but has a result");
    index = SmallIndex();
    index.entries[4].result = "x";
    CHECK(WriteRefusal(index) == "entry 4 has no result, but has a result path");
    index = SmallIndex();
    index.entries[4].resultSize = 2;
    CHECK(WriteRefusal(index) == "entry 4 has no result, but has a result size of 2");
}

TEST_CASE("[0003-CA-11] the writing refuses entries, results and counts out of order or repeated") {
    CacheIndex index = SmallIndex();
    std::swap(index.entries[3], index.entries[4]);
    CHECK(WriteRefusal(index) ==
          "entry 4 has the source path C/bad after C/big, out of the order of the bytes");
    index = SmallIndex();
    index.entries[4].source = "C/bad";
    CHECK(WriteRefusal(index) == "entry 4 repeats the source path C/bad of entry 3");
    index = SmallIndex();
    index.entries[2].result = "m/a/rock";
    CHECK(WriteRefusal(index) == "entries 0 and 2 have the same result path m/a/rock");
    index.entries = {Converted("a", "r"), Converted("b", "s"), Converted("c", "r"), Converted("d", "s")};
    CHECK(WriteRefusal(index) == "entries 0 and 2 have the same result path r");

    index = SmallIndex();
    std::swap(index.entries[0].counts[0], index.entries[0].counts[1]);
    CHECK(WriteRefusal(index) ==
          "entry 0 has the count bones after the count meshes, out of the order of the bytes");
    index = SmallIndex();
    index.entries[0].counts[1].name = "bones";
    CHECK(WriteRefusal(index) == "entry 0 repeats the count bones");
}

TEST_CASE("[0003-CA-11] the writing refuses texts and numbers larger than their fields, with the reason") {
    CacheIndex index = SmallIndex();
    index.entries[0].counts[0].name = std::string(256, 'b');
    CHECK(WriteRefusal(index) == "the name of count 0 of entry 0 has 256 bytes, more than 255");
    index = SmallIndex();
    index.entries[3].messages.emplace_back(4097, 'm');
    CHECK(WriteRefusal(index) == "message 1 of entry 3 has 4097 bytes, more than 4096");
    index = SmallIndex();
    index.entries[3].messages.emplace_back("a\nb");
    CHECK(WriteRefusal(index) == "message 1 of entry 3 has a control character at its byte 1");

    index = SmallIndex();
    index.entries[1].counts.resize(65536);
    CHECK(WriteRefusal(index) == "entry 1 has 65536 counts, more than 65535");
    index = SmallIndex();
    index.entries[1].messages.resize(65536);
    CHECK(WriteRefusal(index) == "entry 1 has 65536 messages, more than 65535");
}

// The limit itself is proved by the reading, which shares the check with the writing: an index of 64 MiB
// goes on to its mark. Writing one would read 64 MiB of texts, tens of seconds in the build without
// optimization.
TEST_CASE("[0003-CA-11] the writing refuses an index larger than 64 MiB before it checks the rules") {
    // The header (20 bytes), an entry of 59 bytes with the path "a" and 16,384 messages of 4,098 bytes.
    CacheIndex index;
    index.entries = {Failed("a")};
    index.entries[0].messages.assign(16'384, std::string(4096, 'm'));
    CHECK(WriteRefusal(index) == "the index has 67141711 bytes, more than 67108864");

    // The header, an entry of 62 bytes with the paths "ab" and "cd", 65,535 counts of 264 bytes and 12,288
    // messages of 4,098 bytes. The counts all have the same name, which the rules would refuse.
    index.entries = {Converted("ab", "cd")};
    index.entries[0].counts.assign(65'535, CacheCount{.name = std::string(255, 'c'), .value = 0});
    index.entries[0].messages.assign(12'288, std::string(4096, 'm'));
    CHECK(WriteRefusal(index) == "the index has 67657546 bytes, more than 67108864");
}

// Since slice 7 (CA-04), the outcome "checked" and the result "height field" of its plan ("Os valores novos
// do índice do cache"), in the same format version: the bytes of each, the values above them refused, and the
// small index of slice 3 read the same. The terms check frees the binary byte of SmallIndexBytes by its line
// (scripts/checks/terms_exceptions.txt), so the names that only these tests use are here, after it.

namespace {

// Where the outcome of entry 1 of SmallIndexBytes is, just before its kind.
constexpr std::size_t kOutcome1At = 174;

} // namespace

TEST_CASE(
    "[0007-CA-04] the small index of slice 3 still reads the same, byte by byte, in the format version 1") {
    CHECK(nexum::assets::kCacheIndexFormatVersion == 1);
    const auto read = ParseCacheIndex(SmallIndexBytes());
    REQUIRE(read.has_value());
    CHECK(*read == SmallIndex());
    const auto again = WriteCacheIndex(*read);
    REQUIRE(again.has_value());
    CHECK(again->size() == kSmallIndexSize);
    CHECK(*again == SmallIndexBytes());
}

TEST_CASE("[0007-CA-04] the outcome 5 is checked, an entry without a result, in the byte of the outcome") {
    // Entry 1, another content, becomes checked: only the byte of its outcome changes.
    CacheIndex checked = SmallIndex();
    checked.entries[1].outcome = CacheOutcome::Checked;
    const Bytes bytes = Patched(kOutcome1At, {0x05});
    const auto written = WriteCacheIndex(checked);
    REQUIRE(written.has_value());
    CHECK(*written == bytes);
    const auto read = ParseCacheIndex(bytes);
    REQUIRE(read.has_value());
    CHECK(*read == checked);
}

TEST_CASE("[0007-CA-04] the result kind 3 is a height field, in the byte of the kind") {
    // Entry 0, converted into a model, becomes converted into a height field: only the byte of its kind
    // changes.
    CacheIndex height = SmallIndex();
    height.entries[0].resultKind = CacheResultKind::HeightField;
    const Bytes bytes = Patched(kKind0At, {0x03});
    const auto written = WriteCacheIndex(height);
    REQUIRE(written.has_value());
    CHECK(*written == bytes);
    const auto read = ParseCacheIndex(bytes);
    REQUIRE(read.has_value());
    CHECK(*read == height);
}

TEST_CASE("[0007-CA-04] a checked entry and a height field keep their counts and messages on the way back") {
    CacheIndex index;
    index.conversionVersion = 2;
    CacheEntry checked = Entry("data/one", 1'000, CacheOutcome::Checked);
    checked.sourceHash = Sha256Of("abc");
    checked.counts = {CacheCount{.name = "count a", .value = 0xFFFF'FFFFU},
                      CacheCount{.name = "count b", .value = 10}};
    checked.messages = {"a message of the check"};
    // A grid of 3 x 2 has 52 + 3 x 2 x 4 bytes.
    CacheEntry height = WithResult(Entry("data/two", 200, CacheOutcome::Converted),
                                   CacheResultKind::HeightField, "heights/two.nxheight", 76);
    height.counts = {CacheCount{.name = "count c", .value = 6}};
    index.entries = {checked, height};
    CheckWayBack(index);
}

TEST_CASE(
    "[0007-CA-04] the reading refuses the values above the new ones, and a checked entry with a result, "
    "with the reason") {
    CHECK(Refusal(Patched(kOutcome0At, {0x06})) == "entry 0 has the outcome 6, which is unknown");
    CHECK(Refusal(Patched(kOutcome1At, {0x06})) == "entry 1 has the outcome 6, which is unknown");
    CHECK(Refusal(Patched(kOutcome0At, {0xFF})) == "entry 0 has the outcome 255, which is unknown");
    CHECK(Refusal(Patched(kKind0At, {0x06})) == "entry 0 has the result kind 6, which is unknown");
    CHECK(Refusal(Patched(kKind0At, {0xFF})) == "entry 0 has the result kind 255, which is unknown");
    // Entry 0, converted into a model, becomes checked with its model.
    CHECK(Refusal(Patched(kOutcome0At, {0x05})) == "entry 0 is not converted, but has a result");
    // Entry 1, another content, becomes checked with a height field.
    CHECK(Refusal(Patched(kOutcome1At, {0x05, 0x03})) == "entry 1 is not converted, but has a result");
    // Entry 1 becomes checked, with a result size or a result path.
    CHECK(Refusal(Patched(kOutcome1At, {0x05, 0x00, 0x00, 0x00, 0x01})) ==
          "entry 1 has no result, but has a result size of 1");
    CHECK(Refusal(Replaced(kOutcome1At, 4, {0x05, 0x00, 0x01, 0x00, 'x'})) ==
          "entry 1 has no result, but has a result path");
}

TEST_CASE(
    "[0007-CA-04] the writing refuses the values above the new ones, and a checked entry with a result, "
    "with the reason") {
    CacheIndex index = SmallIndex();
    index.entries[1].outcome = static_cast<CacheOutcome>(6);
    CHECK(WriteRefusal(index) == "entry 1 has the outcome 6, which is unknown");
    index = SmallIndex();
    index.entries[2].resultKind = static_cast<CacheResultKind>(6);
    CHECK(WriteRefusal(index) == "entry 2 has the result kind 6, which is unknown");
    index = SmallIndex();
    index.entries[0].outcome = CacheOutcome::Checked;
    CHECK(WriteRefusal(index) == "entry 0 is not converted, but has a result");
    index = SmallIndex();
    index.entries[1].outcome = CacheOutcome::Checked;
    index.entries[1].resultKind = CacheResultKind::HeightField;
    index.entries[1].result = "heights/b/old.nxheight";
    CHECK(WriteRefusal(index) == "entry 1 is not converted, but has a result");
    index = SmallIndex();
    index.entries[1].outcome = CacheOutcome::Checked;
    index.entries[1].resultSize = 5;
    CHECK(WriteRefusal(index) == "entry 1 has no result, but has a result size of 5");
}

// Since slice 8 (CA-06), the result "cell field" of ADR 0054, in the same format version: its byte, the
// refusals around it, and the indices made before it read the same.

TEST_CASE("[0008-CA-06] the indices made before the cell field still read the same, byte by byte, in the "
          "format version 1") {
    CHECK(nexum::assets::kCacheIndexFormatVersion == 1);
    // The small index of slice 3.
    const auto first = ParseCacheIndex(SmallIndexBytes());
    REQUIRE(first.has_value());
    CHECK(*first == SmallIndex());
    const auto firstAgain = WriteCacheIndex(*first);
    REQUIRE(firstAgain.has_value());
    CHECK(*firstAgain == SmallIndexBytes());

    // The same index with the values of slice 7: entry 0 is a height field, and entry 1 is checked.
    CacheIndex ofSlice7 = SmallIndex();
    ofSlice7.entries[0].resultKind = CacheResultKind::HeightField;
    ofSlice7.entries[1].outcome = CacheOutcome::Checked;
    Bytes bytes = Patched(kKind0At, {0x03});
    bytes.at(kOutcome1At) = std::byte{0x05};
    const auto second = ParseCacheIndex(bytes);
    REQUIRE(second.has_value());
    CHECK(*second == ofSlice7);
    const auto secondAgain = WriteCacheIndex(*second);
    REQUIRE(secondAgain.has_value());
    CHECK(*secondAgain == bytes);
}

TEST_CASE("[0008-CA-06] the result kind 4 is a cell field, in the byte of the kind") {
    // Entry 0, converted into a model, becomes converted into a cell field: only the byte of its kind
    // changes.
    CacheIndex cells = SmallIndex();
    cells.entries[0].resultKind = CacheResultKind::CellField;
    const Bytes bytes = Patched(kKind0At, {0x04});
    const auto written = WriteCacheIndex(cells);
    REQUIRE(written.has_value());
    CHECK(*written == bytes);
    const auto read = ParseCacheIndex(bytes);
    REQUIRE(read.has_value());
    CHECK(*read == cells);
}

TEST_CASE("[0008-CA-06] a cell field keeps its counts and messages on the way back") {
    CacheIndex index;
    index.conversionVersion = 2;
    // A grid of 3 x 2 has 52 + 3 x 2 bytes.
    CacheEntry cells = WithResult(Entry("data/cells", 200, CacheOutcome::Converted),
                                  CacheResultKind::CellField, "cells/one.nxcells", 58);
    cells.sourceHash = Sha256Of("abc");
    cells.counts = {CacheCount{.name = "count a", .value = 2}, CacheCount{.name = "count b", .value = 6}};
    cells.messages = {"a warning of the conversion"};
    index.entries = {cells, WithResult(Entry("data/heights", 200, CacheOutcome::Converted),
                                       CacheResultKind::HeightField, "heights/one.nxheight", 76)};
    CheckWayBack(index);
}

TEST_CASE("[0008-CA-06] the reading refuses the kinds that are unknown, and a cell field outside the "
          "rules, with the reason") {
    CHECK(Refusal(Patched(kKind0At, {0x06})) == "entry 0 has the result kind 6, which is unknown");
    CHECK(Refusal(Patched(kKind1At, {0x06})) == "entry 1 has the result kind 6, which is unknown");
    CHECK(Refusal(Patched(kKind0At, {0xFF})) == "entry 0 has the result kind 255, which is unknown");
    // Entry 1, another content, becomes a cell field, and then a checked one.
    CHECK(Refusal(Patched(kKind1At, {0x04})) == "entry 1 is not converted, but has a result");
    CHECK(Refusal(Patched(kOutcome1At, {0x05, 0x04})) == "entry 1 is not converted, but has a result");
    // Entry 1 becomes converted into a cell field, still without a path.
    CHECK(Refusal(Patched(kOutcome1At, {0x01, 0x04})) == "the result path of entry 1 is empty");
}

TEST_CASE("[0008-CA-06] the writing refuses the kinds that are unknown, and a cell field outside the "
          "rules, with the reason") {
    CacheIndex index = SmallIndex();
    index.entries[0].resultKind = static_cast<CacheResultKind>(6);
    CHECK(WriteRefusal(index) == "entry 0 has the result kind 6, which is unknown");
    index = SmallIndex();
    index.entries[1].resultKind = CacheResultKind::CellField;
    CHECK(WriteRefusal(index) == "entry 1 is not converted, but has a result");
    index = SmallIndex();
    index.entries[1].outcome = CacheOutcome::Checked;
    index.entries[1].resultKind = CacheResultKind::CellField;
    CHECK(WriteRefusal(index) == "entry 1 is not converted, but has a result");
    index = SmallIndex();
    index.entries[1].outcome = CacheOutcome::Converted;
    index.entries[1].resultKind = CacheResultKind::CellField;
    CHECK(WriteRefusal(index) == "the result path of entry 1 is empty");
    index = SmallIndex();
    index.entries[2].resultKind = CacheResultKind::CellField;
    index.entries[2].result = "m/a/rock";
    CHECK(WriteRefusal(index) == "entries 0 and 2 have the same result path m/a/rock");
}

// Since slice 10 (CA-11), the result "tile field" of ADR 0058, in the same format version: its byte, the
// refusals around it, and the indices made before it read the same.

TEST_CASE("[0010-CA-11] the indices made before the tile field still read the same, byte by byte, in the "
          "format version 1") {
    CHECK(nexum::assets::kCacheIndexFormatVersion == 1);
    // The small index of slice 3.
    const auto first = ParseCacheIndex(SmallIndexBytes());
    REQUIRE(first.has_value());
    CHECK(*first == SmallIndex());
    const auto firstAgain = WriteCacheIndex(*first);
    REQUIRE(firstAgain.has_value());
    CHECK(*firstAgain == SmallIndexBytes());

    // The same index with the values of slices 7 and 8: entry 0 is a height field, entry 1 is checked and
    // entry 2 is a cell field.
    CacheIndex later = SmallIndex();
    later.entries[0].resultKind = CacheResultKind::HeightField;
    later.entries[1].outcome = CacheOutcome::Checked;
    later.entries[2].resultKind = CacheResultKind::CellField;
    Bytes bytes = Patched(kKind0At, {0x03});
    bytes.at(kOutcome1At) = std::byte{0x05};
    bytes.at(kResult2At - 1) = std::byte{0x04};
    const auto second = ParseCacheIndex(bytes);
    REQUIRE(second.has_value());
    CHECK(*second == later);
    const auto secondAgain = WriteCacheIndex(*second);
    REQUIRE(secondAgain.has_value());
    CHECK(*secondAgain == bytes);
}

TEST_CASE("[0010-CA-11] the result kind 5 is a tile field, in the byte of the kind") {
    // Entry 0, converted into a model, becomes converted into a tile field: only the byte of its kind
    // changes.
    CacheIndex tiles = SmallIndex();
    tiles.entries[0].resultKind = CacheResultKind::TileField;
    const Bytes bytes = Patched(kKind0At, {0x05});
    const auto written = WriteCacheIndex(tiles);
    REQUIRE(written.has_value());
    CHECK(*written == bytes);
    const auto read = ParseCacheIndex(bytes);
    REQUIRE(read.has_value());
    CHECK(*read == tiles);
}

TEST_CASE("[0010-CA-11] a tile field keeps its counts and messages on the way back") {
    CacheIndex index;
    index.conversionVersion = 3;
    // A grid of 3 x 2 has 52 + 3 x 2 x 3 bytes.
    CacheEntry tiles = WithResult(Entry("data/tiles", 200, CacheOutcome::Converted),
                                  CacheResultKind::TileField, "tiles/one.nxtiles", 70);
    tiles.sourceHash = Sha256Of("abc");
    tiles.counts = {CacheCount{.name = "count a", .value = 2}, CacheCount{.name = "count b", .value = 6}};
    tiles.messages = {"a warning of the conversion"};
    index.entries = {WithResult(Entry("data/cells", 200, CacheOutcome::Converted), CacheResultKind::CellField,
                                "cells/one.nxcells", 58),
                     tiles};
    CheckWayBack(index);
}

TEST_CASE("[0010-CA-11] the reading refuses the kinds above the tile field, and a tile field outside the "
          "rules, with the reason") {
    CHECK(Refusal(Patched(kKind0At, {0x06})) == "entry 0 has the result kind 6, which is unknown");
    CHECK(Refusal(Patched(kKind1At, {0x06})) == "entry 1 has the result kind 6, which is unknown");
    CHECK(Refusal(Patched(kKind0At, {0xFF})) == "entry 0 has the result kind 255, which is unknown");
    // Entry 1, another content, becomes a tile field, and then a checked one.
    CHECK(Refusal(Patched(kKind1At, {0x05})) == "entry 1 is not converted, but has a result");
    CHECK(Refusal(Patched(kOutcome1At, {0x05, 0x05})) == "entry 1 is not converted, but has a result");
    // Entry 1 becomes converted into a tile field, still without a path.
    CHECK(Refusal(Patched(kOutcome1At, {0x01, 0x05})) == "the result path of entry 1 is empty");
}

TEST_CASE("[0010-CA-11] the writing refuses the kinds above the tile field, and a tile field outside the "
          "rules, with the reason") {
    CacheIndex index = SmallIndex();
    index.entries[0].resultKind = static_cast<CacheResultKind>(6);
    CHECK(WriteRefusal(index) == "entry 0 has the result kind 6, which is unknown");
    index = SmallIndex();
    index.entries[1].resultKind = CacheResultKind::TileField;
    CHECK(WriteRefusal(index) == "entry 1 is not converted, but has a result");
    index = SmallIndex();
    index.entries[1].outcome = CacheOutcome::Checked;
    index.entries[1].resultKind = CacheResultKind::TileField;
    CHECK(WriteRefusal(index) == "entry 1 is not converted, but has a result");
    index = SmallIndex();
    index.entries[1].outcome = CacheOutcome::Converted;
    index.entries[1].resultKind = CacheResultKind::TileField;
    CHECK(WriteRefusal(index) == "the result path of entry 1 is empty");
    index = SmallIndex();
    index.entries[2].resultKind = CacheResultKind::TileField;
    index.entries[2].result = "m/a/rock";
    CHECK(WriteRefusal(index) == "entries 0 and 2 have the same result path m/a/rock");
}
