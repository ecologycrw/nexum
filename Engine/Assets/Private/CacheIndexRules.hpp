#pragma once

// The rules of an index of the cache that the writing and the reading share (Nexum/Assets/CacheIndex.hpp):
// what WriteCacheIndex refuses is exactly what ParseCacheIndex refuses, in the same order and with the same
// reason.

#include <cstddef>

#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Core/Result.hpp"

namespace nexum::assets {

// The size of the whole file against kLargestCacheIndex. The reading checks it before anything else, and the
// writing before it checks the rules, so a huge index is refused without reading its texts.
[[nodiscard]] core::Result<void> CheckCacheIndexSize(std::size_t size);

// Gives the first rule the index breaks: entry by entry, its source path, its place after the entry before
// it, its result, its counts and its messages; and then the paths of the results, each once.
[[nodiscard]] core::Result<void> CheckCacheIndex(const CacheIndex& index);

} // namespace nexum::assets
