#include "Mu/World/MapFolders.hpp"

#include <algorithm>
#include <array>
#include <cstdint>

namespace mu::world {

namespace {

// Maps in a row that share a folder, the first and the last included.
struct SharedFolder {
    std::uint16_t first;
    std::uint16_t last;
    std::uint32_t folder;
};

// The exceptions of the table "A pasta de cada mapa", in its order.
constexpr std::array<SharedFolder, 8> kSharedFolders{{
    {.first = 11, .last = 17, .folder = 12},
    {.first = 52, .last = 52, .folder = 12},
    {.first = 18, .last = 23, .folder = 19},
    {.first = 53, .last = 53, .folder = 19},
    {.first = 24, .last = 29, .folder = 25},
    {.first = 36, .last = 36, .folder = 25},
    {.first = 45, .last = 50, .folder = 47},
    // The number is the one of the server.
    {.first = 32, .last = 32, .folder = 10},
}};

} // namespace

std::uint32_t MapFolderOf(std::uint16_t map) noexcept {
    const auto shared = std::ranges::find_if(
        kSharedFolders, [map](const SharedFolder& maps) { return map >= maps.first && map <= maps.last; });
    return shared != kSharedFolders.end() ? shared->folder : std::uint32_t{map} + 1;
}

} // namespace mu::world
