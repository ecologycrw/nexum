#pragma once

// The numbers of the layout of the model file (Nexum/Assets/Model.hpp), shared by the writing and the
// reading.

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "HeaderStart.hpp"
#include "Nexum/Assets/Model.hpp"

namespace nexum::assets::model_layout {

// "NXMODEL" and the byte 1A.
inline constexpr CacheFormat kFormat{.mark = {std::byte{0x4E}, std::byte{0x58}, std::byte{0x4D},
                                              std::byte{0x4F}, std::byte{0x44}, std::byte{0x45},
                                              std::byte{0x4C}, std::byte{0x1A}},
                                     .version = kModelFormatVersion};

// The blocks, always all of them, in this order.
inline constexpr std::uint32_t kBlockCount = 4;
inline constexpr std::array<std::string_view, kBlockCount> kBlockTypes{"SKEL", "CLIP", "MATL", "MESH"};
inline constexpr std::size_t kBlockTypeSize = 4;

// The options: the bit of a bone that is empty, and the bit of a clip in which the root keeps its X and Y.
// The other bits are reserved.
inline constexpr std::uint8_t kEmptyBone = 0x01;
inline constexpr std::uint8_t kLockRootXY = 0x01;

// The smallest size of each item in the file, which a count read from the file is checked against before any
// memory is asked for it.
inline constexpr std::size_t kSmallestBone = 4; // the options, the parent and an empty name
inline constexpr std::size_t kClipHeader = 3;   // the options and the key count
inline constexpr std::size_t kKeySize = 40;     // the position (12), the rotation (16) and the angles (12)
inline constexpr std::size_t kSmallestMaterial = 5; // the tags and an empty name
inline constexpr std::size_t kMeshHeader = 10;      // the material, the vertex count and the index count
inline constexpr std::size_t kVertexSize = 36;
inline constexpr std::size_t kIndexSize = 4;

} // namespace nexum::assets::model_layout
