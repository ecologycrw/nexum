#include "Mu/Ground/GroundTextures.hpp"

#include <algorithm>
#include <array>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/Ground/GroundNumbers.hpp"
#include "Nexum/Core/Assert.hpp"

namespace mu::ground {

namespace {

// By the numbers of the textures (the spec, section 2).
constexpr std::array<std::string_view, kGroundTextureCount> kTextureNames{
    "TileGrass01.jpg", "TileGrass02.jpg", "TileGround01.jpg", "TileGround02.jpg", "TileGround03.jpg",
    "TileWater01.jpg", "TileWood01.jpg",  "TileRock01.jpg",   "TileRock02.jpg",   "TileRock03.jpg",
    "TileRock04.jpg",  "TileRock05.jpg",  "TileRock06.jpg",   "TileRock07.jpg",   "ExtTile01.jpg",
    "ExtTile02.jpg",   "ExtTile03.jpg",   "ExtTile04.jpg",    "ExtTile05.jpg",    "ExtTile06.jpg",
    "ExtTile07.jpg",   "ExtTile08.jpg",   "ExtTile09.jpg",    "ExtTile10.jpg",    "ExtTile11.jpg",
    "ExtTile12.jpg",   "ExtTile13.jpg",   "ExtTile14.jpg",    "ExtTile15.jpg",    "ExtTile16.jpg"};

constexpr std::string_view kLightName = "TerrainLight.jpg";

struct SpecialGround {
    std::uint32_t folder;
    std::string_view reason;
};

constexpr std::string_view kAnimatedWater = "its water is 32 images that take turns";
constexpr std::string_view kWaterSurface = "it is a surface of water of its own";
constexpr std::string_view kNeverDrawn = "the game never draws it";
constexpr std::string_view kSeeThrough = "one of its textures has parts that are cut out";
constexpr std::string_view kMovingLava = "its lava moves";

// The exceptions of the spec, by the folder of each map (Mu/World/MapFolders.hpp): the table of the textures
// and the notes after it (section 2), and the water that is added to the screen (section 3). The spec gives
// them by the number of the map in the client.
constexpr std::array<SpecialGround, 17> kSpecialGrounds{{
    {.folder = 8, .reason = kAnimatedWater},
    {.folder = 11, .reason = kNeverDrawn},
    // The maps 24 to 29 and 36.
    {.folder = 25, .reason = kWaterSurface},
    {.folder = 40, .reason = kSeeThrough},
    // The maps 45 to 50.
    {.folder = 47, .reason = kSeeThrough},
    {.folder = 52, .reason = kSeeThrough},
    {.folder = 64, .reason = kMovingLava},
    {.folder = 67, .reason = kMovingLava},
    {.folder = 68, .reason = kAnimatedWater},
    {.folder = 70, .reason = kSeeThrough},
    {.folder = 71, .reason = kSeeThrough},
    {.folder = 72, .reason = kSeeThrough},
    {.folder = 73, .reason = kSeeThrough},
    {.folder = 74, .reason = kSeeThrough},
    {.folder = 75, .reason = kSeeThrough},
    {.folder = 81, .reason = kSeeThrough},
    {.folder = 82, .reason = kSeeThrough},
}};

[[nodiscard]] std::string TextureOfMap(std::uint32_t folder, std::string_view name) {
    return assets::TextureCacheName("World" + std::to_string(folder) + "/" + std::string(name));
}

} // namespace

std::string GroundTextureCacheName(std::uint32_t folder, std::uint8_t texture) {
    NEXUM_ASSERT(texture < kGroundTextureCount);
    return TextureOfMap(folder, kTextureNames.at(texture));
}

std::string GroundLightCacheName(std::uint32_t folder) {
    return TextureOfMap(folder, kLightName);
}

std::optional<std::string_view> SpecialGroundOf(std::uint32_t folder) noexcept {
    const auto found = std::ranges::find(kSpecialGrounds, folder, &SpecialGround::folder);
    if (found == kSpecialGrounds.end()) {
        return std::nullopt;
    }
    return found->reason;
}

} // namespace mu::ground
