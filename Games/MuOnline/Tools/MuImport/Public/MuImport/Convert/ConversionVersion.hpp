#pragma once

// The version of the conversion of the importer, one for every kind of file: it grows when the same source
// file starts to give another result in the cache, a model or a texture. Each model and each texture of the
// cache keep it, and so does the index, and an import with another version redoes everything (CA-11 of slice
// 3, "quando muda a versão da conversão, tudo é refeito").

#include <cstdint>

namespace muimport::convert {

inline constexpr std::uint32_t kConversionVersion = 1;

} // namespace muimport::convert
