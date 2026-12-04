// Fuzz target of the textures with transparency of the original game (.OZT) (cmake/NexumFuzzing.cmake), CA-14
// of slice 3: any bytes give a texture or a refusal, and each texture is converted, written in the format of
// the engine and read back (TextureFuzzChecks.hpp).
#include <cstddef>
#include <cstdint>
#include <span>

#include "MuImport/Formats/Texture/TextureFile.hpp"
#include "TextureFuzzChecks.hpp"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const auto file = std::as_bytes(std::span<const std::uint8_t>(data, size));
    muimport::tests::CheckOpenedTexture(muimport::formats::OpenTgaTexture(file), file, true);
    return 0;
}
