#include "MuImport/Convert/TextureConversion.hpp"

#include <utility>

#include "MuImport/Convert/ConversionVersion.hpp"

namespace muimport::convert {

namespace {

[[nodiscard]] nexum::assets::TextureSize SizeOf(const formats::TextureSize& size) noexcept {
    return nexum::assets::TextureSize{.width = size.width, .height = size.height};
}

} // namespace

nexum::assets::Texture ConvertTexture(formats::SourceTexture texture,
                                      const nexum::core::Sha256Digest& source) {
    nexum::assets::Texture converted;
    converted.image = std::move(texture.image);
    converted.original = SizeOf(texture.original);
    converted.logical = SizeOf(texture.logical);
    converted.hasAlpha = texture.hasAlpha;
    converted.hasHoles = texture.hasHoles;
    converted.conversionVersion = kConversionVersion;
    converted.source = source;
    return converted;
}

} // namespace muimport::convert
