// Fuzz target of the reader of the cell grid of the cache (cmake/NexumFuzzing.cmake), [0008-CA-05] and
// [0008-CA-18]: any bytes give a grid or an error, never a crash. A grid read from the bytes is written back
// as exactly the same bytes, because the format has a single way to write each grid (ADR 0044), and its
// origin, read from the header alone, is the one of the grid. A header that the reading of the origin refuses
// makes the reading of the grid refuse it too, with the same reason.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>

#include "Nexum/Assets/CellField.hpp"
#include "Nexum/Assets/Origin.hpp"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const auto bytes = std::as_bytes(std::span<const std::uint8_t>(data, size));
    const auto origin = nexum::assets::ParseCellFieldOrigin(bytes);
    const auto grid = nexum::assets::ParseCellField(bytes);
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
    const auto written = nexum::assets::WriteCellField(*grid);
    if (!written || !std::ranges::equal(*written, bytes)) {
        std::abort();
    }
    return 0;
}
