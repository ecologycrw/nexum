#pragma once

// The conversion of a texture of the original game, as the reading gives it (TextureFile.hpp), to the texture
// of the engine (Nexum/Assets/Texture.hpp), as the plan of slice 3 asks ("A textura (.ktx2)" and CA-10): the
// enlarged image, with its pixels unchanged; the size of the image in the file and the logical size; the
// alpha channel, which follows the kind of the file; the cutout; the conversion version of the importer
// (ConversionVersion.hpp); and the SHA-256 of the whole file. The textures are not compressed and have no
// mipmaps until M3 (ADR 0044, TD-0042).

#include "MuImport/Formats/Texture/TextureFile.hpp"
#include "Nexum/Assets/Texture.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace muimport::convert {

// Converts a texture that OpenTgaTexture or OpenJpegTexture gave, and takes for granted what those readings
// promise: each side of the image a power of two of at most 4,096 pixels, the size in the file and the
// logical size from 1 pixel on each side to the size of the image, and the cutout only with an alpha channel.
// `source` is the SHA-256 of the whole texture file. The image is moved, not copied, and the texture it gives
// passes the rules of nexum::assets::WriteTexture.
[[nodiscard]] nexum::assets::Texture ConvertTexture(formats::SourceTexture texture,
                                                    const nexum::core::Sha256Digest& source);

} // namespace muimport::convert
