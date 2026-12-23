#pragma once

// The folder of each map: the server gives a map by its number, and the files of a map are in a folder with a
// number of its own, which several maps may share. The cache keeps the number of the folder in the names of
// what it has of a map (Mu/Assets/CacheNames.hpp).
//
// The numbers come from the knowledge center, base c405ae907: its spec of the heights of the maps ("Visão
// geral", "A pasta de cada mapa").

#include <cstdint>

namespace mu::world {

// The number of the folder of a map, from the number that the server gives it (HeroLoaded::map): the one of
// the map plus 1, but for the maps that share the folder of another one. Every number has an answer, also the
// one of a map that does not exist: whoever looks for the files finds out that there are none.
[[nodiscard]] std::uint32_t MapFolderOf(std::uint16_t map) noexcept;

} // namespace mu::world
