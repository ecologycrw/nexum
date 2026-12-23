// Fuzz target of the reader of the height grid of the cache (cmake/NexumFuzzing.cmake), [0007-CA-03] and
// [0007-CA-10]: any bytes give a grid or an error, never a crash. A grid read from the bytes is written back
// as exactly the same bytes, because the format has a single way to write each grid (ADR 0044), and its
// origin, read from the header alone, is the one of the grid. A header that the reading of the origin refuses
// makes the reading of the grid refuse it too, with the same reason.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>

#include "Nexum/Assets/HeightField.hpp"
#include "Nexum/Assets/Origin.hpp"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const auto bytes = std::as_bytes(std::span<const std::uint8_t>(data, size));
    const auto origin = nexum::assets::ParseHeightFieldOrigin(bytes);
    const auto grid = nexum::assets::ParseHeightField(bytes);
    if (!origin) {
        if (grid || grid.error().message != origin.error().message) {
            std::abort();
        }
        return 0;
    }
    if (!grid) {
        return 0;
    }
    const nexum::assets::Origin expected{.conversionVersion = grid->conversionVersion,
                                         .source = grid->source};
    if (*origin != expected) {
        std::abort();
    }
    const auto written = nexum::assets::WriteHeightField(*grid);
    if (!written || !std::ranges::equal(*written, bytes)) {
        std::abort();
    }
    return 0;
}
