#pragma once

// The images of the ground of a map in the cache, by the numbers that the cells of the map have, and the maps
// whose ground is not drawn yet. The names and the maps come from the spec of the ground of a map of the
// knowledge center (docs/specs/formatos/chao-do-mapa-map.md, sections 2, 3 and 6.1), base c405ae907 of the
// client. The rule of the names in the cache is in Mu/Assets/CacheNames.hpp.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace mu::ground {

// The path in the cache of a texture of the ground, from the number of the folder of the map and the number
// of the texture, which is less than kGroundTextureCount. Every map has the same names, and each folder has
// images of its own (section 2). The game asks for the .jpg: a .tga of the same name is the one of the grass
// (section 8), and never the one of the ground.
[[nodiscard]] std::string GroundTextureCacheName(std::uint32_t folder, std::uint8_t texture);

// The path in the cache of the image of the light of a map, which has a pixel for each corner (section 6.1).
[[nodiscard]] std::string GroundLightCacheName(std::uint32_t folder);

// Why the ground of a map cannot be drawn as the one of Lorencia, from the number of the folder of the map,
// such as "its lava moves"; nothing for a map that can. These maps need a piece of their own each, which does
// not exist yet (TD-0090). A map that does not exist is not one of them: its files are missing.
[[nodiscard]] std::optional<std::string_view> SpecialGroundOf(std::uint32_t folder) noexcept;

} // namespace mu::ground
