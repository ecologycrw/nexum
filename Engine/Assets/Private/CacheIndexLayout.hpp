#pragma once

// The numbers of the layout of the index of the cache (Nexum/Assets/CacheIndex.hpp), shared by the writing
// and the reading.

#include <cstddef>

#include "HeaderStart.hpp"
#include "Nexum/Assets/CacheIndex.hpp"

namespace nexum::assets::cache_index_layout {

// "NXCACHE" and the byte 1A.
inline constexpr CacheFormat kFormat{.mark = {std::byte{0x4E}, std::byte{0x58}, std::byte{0x43},
                                              std::byte{0x41}, std::byte{0x43}, std::byte{0x48},
                                              std::byte{0x45}, std::byte{0x1A}},
                                     .version = kCacheIndexFormatVersion};

// The start of every header, without a source, and the entry count.
inline constexpr std::size_t kHeaderSize = kHeaderStartSize + 4;

// The smallest size of each item in the file, which a count read from the file is checked against before any
// memory is asked for it. The writing adds the bytes of the texts to them for the size of the file.
// Two empty paths (2 each), the two sizes (8 each), the SHA-256 (32), the outcome, the kind and the numbers
// of counts and of messages (2 each).
inline constexpr std::size_t kSmallestEntry = 58;
inline constexpr std::size_t kSmallestCount = 9;   // an empty name and the value
inline constexpr std::size_t kSmallestMessage = 2; // an empty text

} // namespace nexum::assets::cache_index_layout
