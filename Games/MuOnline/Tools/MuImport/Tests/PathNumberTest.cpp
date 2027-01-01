// The number in a path of the original game (CA-06 of slice 10): one rule, for the folder of the heights of a
// map, the folder and the file of its attributes, and the minimaps among the data tables. A number that does
// not fit in 32 bits is not the one of a map in any of them.
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include <doctest/doctest.h>

#include "MuImport/App/CacheNames.hpp"
#include "MuImport/Convert/FileConversion.hpp"
#include "MuImport/Formats/PathNumber.hpp"

namespace {

using muimport::app::SourceKindOf;
using muimport::convert::SourceKind;
using muimport::formats::TakePathNumber;

TEST_CASE(
    "[0010-CA-06] a number is taken from the start of a text with every digit of it, and nothing else") {
    struct Example {
        std::string_view text;
        std::uint32_t number;
        std::string_view rest;
    };
    for (const Example& example : {
             Example{.text = "1", .number = 1, .rest = ""},
             Example{.text = "43/TerrainHeight.OZB", .number = 43, .rest = "/TerrainHeight.OZB"},
             Example{.text = "10203a4", .number = 10'203, .rest = "a4"},
             Example{.text = "0", .number = 0, .rest = ""},
             Example{.text = "0_Eng.bmd", .number = 0, .rest = "_Eng.bmd"},
             Example{.text = "4294967295.att", .number = 4'294'967'295U, .rest = ".att"},
         }) {
        CAPTURE(example.text);
        std::string_view text = example.text;
        CHECK(TakePathNumber(text) == example.number);
        CHECK(text == example.rest);
    }
}

TEST_CASE("[0010-CA-06] a text without a number as the game writes one gives nothing, and stays the same") {
    for (const std::string_view given :
         {"", "a1", "-1", "+1", " 1", "00", "01", "001", "00a", "4294967296", "4294967297", "04294967297",
          "18446744073709551617", "99999999999999999999999.att"}) {
        CAPTURE(given);
        std::string_view text = given;
        CHECK(TakePathNumber(text) == std::nullopt);
        CHECK(text == given);
    }
}

TEST_CASE("[0010-CA-06] the heights, the attributes and the minimaps follow the same rule in their paths") {
    const auto heights = [](const std::string& number) {
        return SourceKindOf("World" + number + "/TerrainHeight.OZB") == SourceKind::EightBitHeights;
    };
    const auto attributesOfFolder = [](const std::string& number) {
        return SourceKindOf("World" + number + "/EncTerrain1.att") == SourceKind::Attributes;
    };
    const auto attributesOfFile = [](const std::string& number) {
        return SourceKindOf("World1/EncTerrain" + number + ".att") == SourceKind::Attributes;
    };
    const auto minimap = [](const std::string& number) {
        return SourceKindOf("Local/Eng/Minimap/Minimap_World" + number + "_Eng.bmd") == SourceKind::Table;
    };
    for (const std::string number : {"1", "10", "82", "4294967295"}) {
        CAPTURE(number);
        CHECK(heights(number));
        CHECK(attributesOfFolder(number));
        CHECK(attributesOfFile(number));
        CHECK(minimap(number));
    }
    // The last ones do not fit in 32 bits. The two in the middle are 0 and 1 in their 32 lowest bits.
    for (const std::string number : {"", "a", "01", "00", "1a", "-1", "4294967296", "4294967297",
                                     "18446744073709551617", "99999999999999999999999"}) {
        CAPTURE(number);
        CHECK_FALSE(heights(number));
        CHECK_FALSE(attributesOfFolder(number));
        CHECK_FALSE(attributesOfFile(number));
        CHECK_FALSE(minimap(number));
    }
    // The folders and the files of the maps count from 1, and a minimap may be the 0.
    CHECK_FALSE(heights("0"));
    CHECK_FALSE(attributesOfFolder("0"));
    CHECK_FALSE(attributesOfFile("0"));
    CHECK(minimap("0"));
    // The minimap whose number does not fit goes on as any other .bmd at a path without a profile.
    CHECK(SourceKindOf("Local/Eng/Minimap/Minimap_World4294967297_Eng.bmd") == SourceKind::Model);
}

} // namespace
