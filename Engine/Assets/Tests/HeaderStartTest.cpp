// The start that the headers of the model, of the index and of the three grids (of heights, of cells and of
// tiles) share (CA-06 of slice 10): the mark, the format version, the reserved field, the conversion version
// and, but in the index, the SHA-256 of the source. One function reads it for the five, so each format is
// asked here for the same bytes and for the same reasons, at each byte where a start can go wrong or be cut.
// The bytes are written out from the layouts of ADR 0044, ADR 0052, ADR 0054 and ADR 0058, and every reason
// is the one that the first four readings gave when each one had a copy of its own.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <doctest/doctest.h>

#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Assets/CellField.hpp"
#include "Nexum/Assets/HeightField.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Assets/TileField.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace {

using Bytes = std::vector<std::byte>;
using nexum::core::Sha256Digest;

constexpr std::uint32_t kConversionVersion = 0x05060708;

// Where each field of the start is, and the bytes of a whole start.
constexpr std::size_t kMarkEndAt = 7;
constexpr std::size_t kFormatVersionAt = 8;
constexpr std::size_t kReservedAt = 10;
constexpr std::size_t kConversionAt = 12;
constexpr std::size_t kSourceAt = 16;
constexpr std::size_t kStartWithSource = 48;

[[nodiscard]] Sha256Digest SourceHash() {
    return nexum::core::Sha256Of(std::as_bytes(std::span(std::string_view("abc"))));
}

template <typename Value>
[[nodiscard]] std::string ReasonOf(const nexum::core::Result<Value>& read) {
    return read ? std::string("no reason: the reading accepts it") : read.error().message;
}

// A format, with its smallest file and the reasons of its readings.
struct Format {
    std::string_view letters;
    bool hasSource = true;
    // The three grids read their whole header, of 52 bytes, as a part, so a cut anywhere in it has one
    // reason.
    bool headerInOnePart = false;
    Bytes file;
    std::string (*reason)(std::span<const std::byte>);
    // The reading of the header alone, which the index does not have.
    std::string (*originReason)(std::span<const std::byte>);
};

[[nodiscard]] Bytes Written(const nexum::core::Result<Bytes>& written) {
    REQUIRE(written.has_value());
    return *written;
}

[[nodiscard]] std::vector<Format> Formats() {
    nexum::assets::Model model;
    model.conversionVersion = kConversionVersion;
    model.source = SourceHash();
    nexum::assets::CacheIndex index;
    index.conversionVersion = kConversionVersion;
    nexum::assets::HeightField heights;
    heights.conversionVersion = kConversionVersion;
    heights.source = SourceHash();
    heights.columns = 1;
    heights.rows = 1;
    heights.heights = {0.0F};
    nexum::assets::CellField cells;
    cells.conversionVersion = kConversionVersion;
    cells.source = SourceHash();
    cells.columns = 1;
    cells.rows = 1;
    cells.cells = {0};
    nexum::assets::TileField tiles;
    tiles.conversionVersion = kConversionVersion;
    tiles.source = SourceHash();
    tiles.columns = 1;
    tiles.rows = 1;
    tiles.lower = {0};
    tiles.upper = {0};
    tiles.blend = {0};
    using View = std::span<const std::byte>;
    return {
        Format{.letters = "NXMODEL",
               .file = Written(nexum::assets::WriteModel(model)),
               .reason = [](View bytes) { return ReasonOf(nexum::assets::ParseModel(bytes)); },
               .originReason = [](View bytes) { return ReasonOf(nexum::assets::ParseModelOrigin(bytes)); }},
        Format{.letters = "NXCACHE",
               .hasSource = false,
               .file = Written(nexum::assets::WriteCacheIndex(index)),
               .reason = [](View bytes) { return ReasonOf(nexum::assets::ParseCacheIndex(bytes)); },
               .originReason = nullptr},
        Format{.letters = "NXHEIGH",
               .headerInOnePart = true,
               .file = Written(nexum::assets::WriteHeightField(heights)),
               .reason = [](View bytes) { return ReasonOf(nexum::assets::ParseHeightField(bytes)); },
               .originReason =
                   [](View bytes) { return ReasonOf(nexum::assets::ParseHeightFieldOrigin(bytes)); }},
        Format{
            .letters = "NXCELLS",
            .headerInOnePart = true,
            .file = Written(nexum::assets::WriteCellField(cells)),
            .reason = [](View bytes) { return ReasonOf(nexum::assets::ParseCellField(bytes)); },
            .originReason = [](View bytes) { return ReasonOf(nexum::assets::ParseCellFieldOrigin(bytes)); }},
        Format{
            .letters = "NXTILES",
            .headerInOnePart = true,
            .file = Written(nexum::assets::WriteTileField(tiles)),
            .reason = [](View bytes) { return ReasonOf(nexum::assets::ParseTileField(bytes)); },
            .originReason = [](View bytes) { return ReasonOf(nexum::assets::ParseTileFieldOrigin(bytes)); }},
    };
}

// The reason of every reading of the format, which must all give the same one.
[[nodiscard]] std::string ReasonIn(const Format& format, std::span<const std::byte> bytes) {
    std::string reason = format.reason(bytes);
    if (format.originReason != nullptr) {
        CHECK(format.originReason(bytes) == reason);
    }
    return reason;
}

// The file of the format with other bytes from `at` on.
[[nodiscard]] Bytes With(const Format& format, std::size_t at, std::initializer_list<std::uint8_t> values) {
    Bytes bytes = format.file;
    for (const std::uint8_t value : values) {
        bytes.at(at++) = std::byte{value};
    }
    return bytes;
}

[[nodiscard]] std::string NoMark(const Format& format) {
    return "the data does not start with the mark " + std::string(format.letters);
}

TEST_CASE("[0010-CA-06] the five formats start with the same fields, byte by byte, each one with its mark") {
    constexpr std::array<std::uint8_t, kStartWithSource - kFormatVersionAt> kAfterTheMark{
        0x01, 0x00,                                     // format version 1
        0x00, 0x00,                                     // reserved
        0x08, 0x07, 0x06, 0x05,                         // the conversion version, the lowest byte first
        0xBA, 0x78, 0x16, 0xBF, 0x8F, 0x01, 0xCF, 0xEA, // the SHA-256 of "abc" (FIPS 180-4)
        0x41, 0x41, 0x40, 0xDE, 0x5D, 0xAE, 0x22, 0x23, //
        0xB0, 0x03, 0x61, 0xA3, 0x96, 0x17, 0x7A, 0x9C, //
        0xB4, 0x10, 0xFF, 0x61, 0xF2, 0x00, 0x15, 0xAD, //
    };
    for (const Format& format : Formats()) {
        CAPTURE(format.letters);
        Bytes expected;
        for (const char letter : format.letters) {
            expected.push_back(static_cast<std::byte>(letter));
        }
        expected.push_back(std::byte{0x1A});
        for (const std::uint8_t value : kAfterTheMark) {
            expected.push_back(std::byte{value});
        }
        expected.resize(format.hasSource ? kStartWithSource : kSourceAt);
        REQUIRE(format.file.size() > expected.size());
        CHECK(std::ranges::equal(std::span(format.file).first(expected.size()), expected));
        // The files that the refusals below change are good ones.
        CHECK(format.reason(format.file) == "no reason: the reading accepts it");
    }
}

TEST_CASE("[0010-CA-06] the origin read from the start of a header is the one that was written") {
    const nexum::assets::Origin origin{.conversionVersion = kConversionVersion, .source = SourceHash()};
    const std::vector<Format> formats = Formats();
    CHECK(nexum::assets::ParseModelOrigin(formats[0].file).value() == origin);
    CHECK(nexum::assets::ParseCacheIndex(formats[1].file).value().conversionVersion == kConversionVersion);
    CHECK(nexum::assets::ParseHeightFieldOrigin(formats[2].file).value() == origin);
    CHECK(nexum::assets::ParseCellFieldOrigin(formats[3].file).value() == origin);
    CHECK(nexum::assets::ParseTileFieldOrigin(formats[4].file).value() == origin);
}

TEST_CASE("[0010-CA-06] each format refuses any other mark, the ones of the other formats included") {
    const std::vector<Format> formats = Formats();
    for (const Format& format : formats) {
        CAPTURE(format.letters);
        for (std::size_t at = 0; at <= kMarkEndAt; ++at) {
            CAPTURE(at);
            const auto changed =
                static_cast<std::uint8_t>(std::to_integer<std::uint8_t>(format.file[at]) + 1);
            CHECK(ReasonIn(format, With(format, at, {changed})) == NoMark(format));
        }
        for (const Format& other : formats) {
            if (other.letters != format.letters) {
                CAPTURE(other.letters);
                Bytes withOtherMark = format.file;
                std::ranges::copy(std::span(other.file).first(kFormatVersionAt), withOtherMark.begin());
                CHECK(ReasonIn(format, withOtherMark) == NoMark(format));
            }
        }
    }
}

TEST_CASE("[0010-CA-06] each format refuses another format version and a reserved field other than 0, in "
          "this order after the mark") {
    for (const Format& format : Formats()) {
        CAPTURE(format.letters);
        const auto unknown = [](int version) {
            return "the format version " + std::to_string(version) +
                   " is unknown: this Nexum reads the version 1";
        };
        const auto notZero = [](int value) {
            return "the reserved field of the header is " + std::to_string(value) + ", not 0";
        };
        CHECK(ReasonIn(format, With(format, kFormatVersionAt, {0x00})) == unknown(0));
        CHECK(ReasonIn(format, With(format, kFormatVersionAt, {0x02})) == unknown(2));
        CHECK(ReasonIn(format, With(format, kFormatVersionAt + 1, {0x01})) == unknown(257));
        CHECK(ReasonIn(format, With(format, kReservedAt, {0x01})) == notZero(1));
        CHECK(ReasonIn(format, With(format, kReservedAt + 1, {0x80})) == notZero(32'768));
        // Everything wrong at once, and then without the wrong mark.
        CHECK(ReasonIn(format, With(format, kMarkEndAt, {0x0A, 0x02, 0x00, 0x01})) == NoMark(format));
        CHECK(ReasonIn(format, With(format, kFormatVersionAt, {0x02, 0x00, 0x01})) == unknown(2));
    }
}

TEST_CASE(
    "[0010-CA-06] each format refuses a start that is cut, at any byte, with the reason and the place") {
    struct Field {
        std::size_t at;
        std::size_t size;
        std::string_view name;
    };
    constexpr std::array kFields{
        Field{.at = kFormatVersionAt, .size = 2, .name = "the format version"},
        Field{.at = kReservedAt, .size = 2, .name = "the reserved field of the header"},
        Field{.at = kConversionAt, .size = 4, .name = "the conversion version"},
        Field{.at = kSourceAt, .size = 32, .name = "the SHA-256 of the source"},
    };
    const auto cut = [](const Field& field, std::size_t end) {
        return "the data is cut in " + std::string(field.name) + ": " + std::to_string(field.size) +
               " bytes from byte " + std::to_string(field.at) + ", but the data ends at byte " +
               std::to_string(end);
    };
    constexpr Field kHeader{.at = 0, .size = 52, .name = "the header"};
    for (const Format& format : Formats()) {
        CAPTURE(format.letters);
        const std::size_t whole = format.hasSource ? kStartWithSource : kSourceAt;
        for (std::size_t end = 0; end < whole; ++end) {
            CAPTURE(end);
            const std::string reason = ReasonIn(format, std::span(format.file).first(end));
            if (format.headerInOnePart) {
                CHECK(reason == cut(kHeader, end));
            } else if (end < kFormatVersionAt) {
                CHECK(reason == NoMark(format));
            } else {
                const auto next = std::ranges::find_if(
                    kFields, [end](const Field& field) { return end < field.at + field.size; });
                REQUIRE(next != kFields.end());
                CHECK(reason == cut(*next, end));
            }
        }
    }
}

} // namespace
