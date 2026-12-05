#pragma once

// The .OZT of 2 × 2 of the knowledge center (docs/specs/formatos/texturas-ozj-ozt.md, "Vetores", ".OZT de
// 2 × 2"), which the tests of the reading, of the conversions and of the commands share. Its top-left pixel
// has an alpha of 0x3F, which turns the cutout on.

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <vector>

namespace muimport::tests {

[[nodiscard]] inline std::vector<std::byte> KnowledgeCenterTgaTexture() {
    std::vector<std::byte> file;
    for (const std::uint8_t value : std::initializer_list<std::uint8_t>{
             0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
             0x00, 0x00, 0x00, 0x02, 0x00, 0x02, 0x00, 0x20, 0x08, 0x01, 0x02, 0x03, 0xFF,
             0x04, 0x05, 0x06, 0x40, 0x07, 0x08, 0x09, 0x3F, 0x0A, 0x0B, 0x0C, 0x00}) {
        file.push_back(std::byte{value});
    }
    return file;
}

} // namespace muimport::tests
