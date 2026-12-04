// Fuzz target of the texture reader (cmake/NexumFuzzing.cmake): any bytes give a texture or an error, never a
// crash; and a texture read from the bytes is written back as exactly the same bytes, because the format has
// a single way to write each texture (ADR 0044).
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>

#include "Nexum/Assets/Texture.hpp"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const auto bytes = std::as_bytes(std::span<const std::uint8_t>(data, size));
    const auto texture = nexum::assets::ParseTexture(bytes);
    if (!texture) {
        return 0;
    }
    const auto written = nexum::assets::WriteTexture(*texture);
    if (!written || !std::ranges::equal(*written, bytes)) {
        std::abort();
    }
    return 0;
}
