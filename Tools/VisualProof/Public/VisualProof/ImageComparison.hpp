#pragma once

#include <cstdint>
#include <filesystem>
#include <string_view>

#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Result.hpp"

namespace visualproof {

// The largest difference allowed in each channel of each pixel, in levels from 0 to 255, and how many pixels
// may still be beyond it. Each scene states its own tolerance next to it (docs/VISUAL.md): the one of slice 0
// is 1 level and no pixel beyond (CA-07 of specs/0000-fundacao/spec.md); those of the model viewer, with and
// without its tools, are 1 level and at most 5 pixels beyond, which the GPU drawn by software on Linux needs
// (CA-18 of specs/0004-visualizador/spec.md and CA-15 of specs/0005-imgui/spec.md, TD-0056).
struct Tolerance {
    std::uint8_t levels = 0;
    std::uint32_t pixelsBeyond = 0;
};

// What an approved comparison measured.
struct Approval {
    std::uint64_t pixels = 0;
    // The largest difference in any channel of the pixels within the levels of the tolerance.
    std::uint8_t largestDifference = 0;
    // The pixels beyond the levels: never more than the tolerance allows.
    std::uint64_t pixelsBeyond = 0;
};

// Refuses an image without pixels or with a single color: an empty, black or single-color image fails
// whatever it is compared with (docs/VISUAL.md). `name` says which image it is, for the message.
[[nodiscard]] nexum::core::Result<void> CheckHasContent(const nexum::core::Image& image,
                                                        std::string_view name);

// Approves the capture when both images have content and the same size, and no channel of any pixel of the
// capture is farther than the levels of the tolerance from the same channel of the approved image, but in at
// most the pixels the tolerance allows beyond them. Otherwise the error says why: the sizes, or how many
// pixels are beyond the levels and the first of them, row by row.
[[nodiscard]] nexum::core::Result<Approval>
CompareImages(const nexum::core::Image& capture, const nexum::core::Image& approved, Tolerance tolerance);

// The same, with both images read from PNG files. A file that cannot be read is refused, with its path.
[[nodiscard]] nexum::core::Result<Approval> CompareFiles(const std::filesystem::path& capture,
                                                         const std::filesystem::path& approved,
                                                         Tolerance tolerance);

} // namespace visualproof
