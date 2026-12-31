// The names of the images of the ground of a map in the cache, and the maps whose ground is not drawn yet
// (Mu/Ground/GroundTextures.hpp), against the tables of the knowledge center
// (docs/specs/formatos/chao-do-mapa-map.md, sections 2, 3 and 6.1), written here again, by hand.
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>

#include "Mu/Ground/GroundNumbers.hpp"
#include "Mu/Ground/GroundTextures.hpp"
#include "Mu/World/MapFolders.hpp"

using mu::ground::GroundLightCacheName;
using mu::ground::GroundTextureCacheName;
using mu::ground::SpecialGroundOf;
using mu::world::MapFolderOf;

TEST_CASE("[0010-CA-19] each of the 30 textures of the ground is the .jpg of its name, in the folder of the "
          "map") {
    // The table of the section 2, in the letters of the cache.
    constexpr std::array<std::string_view, 30> kNames{
        "tilegrass01", "tilegrass02", "tileground01", "tileground02", "tileground03", "tilewater01",
        "tilewood01",  "tilerock01",  "tilerock02",   "tilerock03",   "tilerock04",   "tilerock05",
        "tilerock06",  "tilerock07",  "exttile01",    "exttile02",    "exttile03",    "exttile04",
        "exttile05",   "exttile06",   "exttile07",    "exttile08",    "exttile09",    "exttile10",
        "exttile11",   "exttile12",   "exttile13",    "exttile14",    "exttile15",    "exttile16"};
    REQUIRE(kNames.size() == mu::ground::kGroundTextureCount);
    for (std::size_t number = 0; number < kNames.size(); ++number) {
        const std::string ending = "/" + std::string(kNames.at(number)) + ".jpg.ktx2";
        CHECK(GroundTextureCacheName(1, static_cast<std::uint8_t>(number)) == "textures/world1" + ending);
        CHECK(GroundTextureCacheName(82, static_cast<std::uint8_t>(number)) == "textures/world82" + ending);
    }
    CHECK(GroundLightCacheName(1) == "textures/world1/terrainlight.jpg.ktx2");
    CHECK(GroundLightCacheName(31) == "textures/world31/terrainlight.jpg.ktx2");
}

TEST_CASE("[0010-CA-19] the maps with a special ground say what is special, and no other map is one") {
    struct Special {
        std::string_view reason;
        // By their numbers in the client, as the knowledge center gives them.
        std::initializer_list<std::uint16_t> maps;
    };
    const std::array<Special, 5> special{
        {{"its water is 32 images that take turns", {7, 67}},
         {"the game never draws it", {10}},
         {"it is a surface of water of its own", {24, 25, 26, 27, 28, 29, 36}},
         {"its lava moves", {63, 66}},
         {"one of its textures has parts that are cut out",
          {51, 39, 45, 46, 47, 48, 49, 50, 69, 70, 71, 72, 73, 74, 80, 81}}}};
    std::size_t found = 0;
    for (std::uint16_t map = 0; map < 200; ++map) {
        CAPTURE(map);
        const auto group = std::ranges::find_if(special, [map](const Special& each) {
            return std::ranges::find(each.maps, map) != each.maps.end();
        });
        const auto expected =
            group == special.end() ? std::nullopt : std::optional<std::string_view>{group->reason};
        CHECK(SpecialGroundOf(MapFolderOf(map)) == expected);
        found += expected ? 1U : 0U;
    }
    CHECK(found == 28);
    // The folders that the plan of slice 10 names.
    for (const std::uint32_t folder :
         {8U, 68U, 11U, 25U, 40U, 47U, 52U, 70U, 71U, 72U, 73U, 74U, 75U, 64U, 67U, 81U, 82U}) {
        CHECK(SpecialGroundOf(folder).has_value());
    }
    // The Battle Castle has another sun, and not another ground.
    CHECK_FALSE(SpecialGroundOf(mu::ground::kBattleCastleFolder).has_value());
}
