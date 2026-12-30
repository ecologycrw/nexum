#pragma once

// The version of the conversion of the importer, one for every kind of file: it grows when the same source
// file starts to give another result in the cache, or another outcome. Each model, each texture, each height
// grid, each cell grid and each tile grid of the cache keep it, and so does the index, and an import with
// another version redoes everything (CA-11 of slice 3, "quando muda a versão da conversão, tudo é refeito").
//
// Version 2 comes from slice 7, for the reason that ADR 0052 gives. Version 3 comes from slice 10 (P-0064 of
// docs/PROPOSALS.md): the warnings of the attributes of a map say when the original game never opens the
// file, and the index of a cache of version 2 would keep the old text for a file that did not change. In
// both, the results of the version before come out the same, with only the new version in their header. The
// tile grids of the ground came in slice 10 too, and no index of before has an entry of them.

#include <cstdint>

namespace muimport::convert {

inline constexpr std::uint32_t kConversionVersion = 3;

} // namespace muimport::convert
