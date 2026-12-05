// Fuzz target of the reader of the index of the cache (cmake/NexumFuzzing.cmake): any bytes give an index or
// an error, never a crash; and an index read from the bytes is written back as exactly the same bytes,
// because the format has a single way to write each index (ADR 0044).
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>

#include "Nexum/Assets/CacheIndex.hpp"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const auto bytes = std::as_bytes(std::span<const std::uint8_t>(data, size));
    const auto index = nexum::assets::ParseCacheIndex(bytes);
    if (!index) {
        return 0;
    }
    const auto written = nexum::assets::WriteCacheIndex(*index);
    if (!written || !std::ranges::equal(*written, bytes)) {
        std::abort();
    }
    return 0;
}
