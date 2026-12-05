// Fuzz target of the model reader (cmake/NexumFuzzing.cmake): any bytes give a model or an error, never a
// crash; and a model read from the bytes is written back as exactly the same bytes, because the format has a
// single way to write each model (ADR 0044).
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>

#include "Nexum/Assets/Model.hpp"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const auto bytes = std::as_bytes(std::span<const std::uint8_t>(data, size));
    const auto model = nexum::assets::ParseModel(bytes);
    if (!model) {
        return 0;
    }
    const auto written = nexum::assets::WriteModel(*model);
    if (!written || !std::ranges::equal(*written, bytes)) {
        std::abort();
    }
    return 0;
}
