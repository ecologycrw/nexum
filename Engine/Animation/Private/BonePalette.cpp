#include "Nexum/Animation/BonePalette.hpp"

#include <cstddef>
#include <span>

#include "Nexum/Core/Assert.hpp"

namespace nexum::animation {

void WritePalette(std::span<const core::Mat4> pose, const core::Mat4& placement,
                  std::span<PaletteBone> palette) {
    NEXUM_ASSERT(palette.size() == pose.size());
    constexpr std::size_t kRows = 3;
    constexpr std::size_t kColumns = 4;
    for (std::size_t bone = 0; bone < pose.size(); ++bone) {
        const core::Mat4 world = placement * pose[bone];
        // The matrices of the core keep a column after the other: world[column][row].
        for (std::size_t row = 0; row < kRows; ++row) {
            for (std::size_t column = 0; column < kColumns; ++column) {
                palette[bone].rows[(row * kColumns) + column] =
                    world[static_cast<core::Mat4::length_type>(column)]
                         [static_cast<core::Mat4::length_type>(row)];
            }
        }
    }
}

} // namespace nexum::animation
