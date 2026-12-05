#pragma once

// What the two texture files share, as the knowledge center describes it
// (docs/specs/formatos/texturas-ozj-ozt.md, "Marcador MUX", "Ler a imagem" and "Aumentar até potência de 2"):
// the refusals, the limit of the sides, and the enlargement to powers of two with the logical size.

#include <cstdint>
#include <string>
#include <string_view>

#include "MuImport/Formats/Texture/TextureFile.hpp"
#include "Nexum/Core/Rgba8.hpp"

namespace muimport::formats {

// A refusal of the Nexum's own, and one that the original game makes too.
[[nodiscard]] tl::unexpected<TextureRefusal> Refused(std::string message);
[[nodiscard]] tl::unexpected<TextureRefusal> RefusedLikeOriginal(std::string message);

// Refuses a side of 0 pixels or larger than kLargestTextureSide times the scale of the mark. The original
// game refuses the larger side too. `what` names the side: "width" or "height".
[[nodiscard]] TextureResult<void> CheckTextureSide(std::uint32_t side, std::string_view what,
                                                   std::uint32_t markScale);

// The texture for an image of the file of the size `original`, with both sides already checked by
// CheckTextureSide: each side is enlarged to the next power of two, the whole image is filled with `border`,
// and the logical size is the enlarged one divided by the scale of the mark, or by 1 when a side is smaller
// than that scale. The reader then puts the pixels of the file in the top-left corner and decides the alpha
// channel and the cutout, which start off.
[[nodiscard]] SourceTexture EnlargedTexture(TextureSize original, std::uint32_t markScale,
                                            nexum::core::Rgba8 border);

} // namespace muimport::formats
