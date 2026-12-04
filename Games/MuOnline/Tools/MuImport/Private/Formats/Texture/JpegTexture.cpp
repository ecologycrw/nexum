// The texture without transparency (.OZJ), as the knowledge center describes it
// (docs/specs/formatos/texturas-ozj-ozt.md, "Estrutura" and "Ler a imagem"): 24 bytes of prefix and a JPEG,
// opened with an alpha of 255. The decoder is the one of libjpeg-turbo, through its TurboJPEG interface, and
// this folder is the only place that may use it (INV-10, ADR 0033 and ADR 0044).

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <turbojpeg.h>

#include "MuImport/Formats/Texture/TextureFile.hpp"
#include "Nexum/Core/ByteReader.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "TextureRules.hpp"

namespace muimport::formats {

namespace {

using nexum::core::ByteReader;
using nexum::core::MakeError;
using nexum::core::Result;
using nexum::core::Rgba8;

// Every JPEG starts with the marker of the start of the image.
constexpr std::array<std::byte, 2> kJpegStart{std::byte{0xFF}, std::byte{0xD8}};

// The limits of the decoder are rules of the Nexum's own: the knowledge center does not describe the decoder
// of the original game.
//
// The scans of a progressive JPEG: a crafted file with many scans and no image data keeps a decoder busy for
// a long time. This is the limit libjpeg-turbo itself gives that guard in its older interface (the flag
// TJFLAG_LIMITSCANS).
constexpr int kLargestScanCount = 500;
// The memory, in MiB, of the coefficients that a progressive JPEG keeps for the whole image. Those of the
// largest image the limit of the sides allows, 4,096 × 4,096 pixels with three colors at full resolution,
// take 96 MiB (64 coefficients of 2 bytes for each block of 8 × 8 pixels); the rest leaves room for the other
// buffers of the decoder.
constexpr int kLargestDecoderMemory = 128;

// The decoder gives red, green and blue, and the reading adds the alpha.
constexpr std::size_t kBytesPerDecodedPixel = 3;
constexpr std::uint8_t kOpaqueAlpha = 255;
// The border around the image of the file: black and opaque ("Aumentar até potência de 2").
constexpr Rgba8 kOpaqueBorder{.r = 0, .g = 0, .b = 0, .a = kOpaqueAlpha};

// An instance of the decoder (a tjhandle), destroyed when it leaves the scope.
struct DecoderDeleter {
    void operator()(void* decoder) const noexcept { tj3Destroy(decoder); }
};
using Decoder = std::unique_ptr<void, DecoderDeleter>;

// The bytes as the C interface of the decoder takes them: a copy, because the rules of the code forbid
// casting a pointer to bytes into a pointer to unsigned char. It costs at most the size of the file, which is
// already in memory.
[[nodiscard]] std::vector<unsigned char> AsUnsignedChars(std::span<const std::byte> bytes) {
    std::vector<unsigned char> copy(bytes.size());
    if (!bytes.empty()) {
        std::memcpy(copy.data(), bytes.data(), bytes.size());
    }
    return copy;
}

// The bytes as "FF D8", for the messages.
[[nodiscard]] std::string HexText(std::span<const std::byte> bytes) {
    constexpr std::string_view kDigits = "0123456789ABCDEF";
    std::string text;
    for (const std::byte value : bytes) {
        const auto number = std::to_integer<std::size_t>(value);
        if (!text.empty()) {
            text += ' ';
        }
        text += kDigits[number / 16U];
        text += kDigits[number % 16U];
    }
    return text;
}

// Why the decoder stopped while reading `what`: a warning, at which it stops, or an error.
[[nodiscard]] std::string DecoderFailure(void* decoder, std::string_view what) {
    const std::string_view how = tj3GetErrorCode(decoder) == TJERR_WARNING ? "warned" : "failed";
    return "the JPEG decoder " + std::string(how) + " while reading " + std::string(what) + ": " +
           tj3GetErrorStr(decoder);
}

// A decoder that stops at the first warning, uses the most accurate calculations (the accurate inverse DCT
// and the smooth upsampling of the colors) and has the limits above. It keeps none of the extra markers,
// such as a profile of colors, which the reading does not use.
[[nodiscard]] Result<Decoder> StartDecoder() {
    Decoder decoder{tj3Init(TJINIT_DECOMPRESS)};
    if (!decoder) {
        return MakeError(std::string("could not start the JPEG decoder: ") + tj3GetErrorStr(nullptr));
    }
    struct Setting {
        int parameter = 0;
        int value = 0;
        std::string_view name;
    };
    for (const Setting& setting : {Setting{TJPARAM_STOPONWARNING, 1, "the stop at the first warning"},
                                   Setting{TJPARAM_FASTDCT, 0, "the accurate inverse DCT"},
                                   Setting{TJPARAM_FASTUPSAMPLE, 0, "the smooth upsampling"},
                                   Setting{TJPARAM_SCANLIMIT, kLargestScanCount, "the limit of scans"},
                                   Setting{TJPARAM_MAXMEMORY, kLargestDecoderMemory, "the limit of memory"},
                                   Setting{TJPARAM_SAVEMARKERS, 0, "the markers it keeps"}}) {
        if (tj3Set(decoder.get(), setting.parameter, setting.value) != 0) {
            return MakeError("could not set " + std::string(setting.name) +
                             " of the JPEG decoder: " + tj3GetErrorStr(decoder.get()));
        }
    }
    return decoder;
}

// The decoder turns only grayscale, RGB and YCbCr into RGB.
[[nodiscard]] Result<void> CheckColors(int colors) {
    if (colors == TJCS_CMYK || colors == TJCS_YCCK) {
        return MakeError(std::string("the JPEG has its colors in ") +
                         (colors == TJCS_CMYK ? "CMYK" : "YCCK") +
                         ", which the decoder does not turn into RGB");
    }
    return {};
}

} // namespace

TextureResult<std::span<const std::byte>> JpegOfTexture(std::span<const std::byte> file) {
    ByteReader reader(file);
    if (auto prefix = reader.Skip(kJpegTexturePrefixSize, "the prefix"); !prefix) {
        return RefusedLikeOriginal(std::move(prefix.error().message));
    }
    auto start = reader.ReadBytes(kJpegStart.size(), "the start of the JPEG");
    if (!start) {
        return RefusedLikeOriginal(std::move(start.error().message));
    }
    if (!std::equal(kJpegStart.begin(), kJpegStart.end(), start->begin())) {
        return RefusedLikeOriginal("the bytes after the prefix are not a JPEG: they start with " +
                                   HexText(*start) + ", and a JPEG starts with " + HexText(kJpegStart));
    }
    return file.subspan(kJpegTexturePrefixSize);
}

TextureResult<SourceTexture> OpenJpegTexture(std::span<const std::byte> file) {
    const std::uint32_t markScale = ReadMarkScale(file);
    auto jpeg = JpegOfTexture(file);
    if (!jpeg) {
        return tl::unexpected(jpeg.error());
    }
    auto decoder = StartDecoder();
    if (!decoder) {
        return Refused(std::move(decoder.error().message));
    }
    void* const handle = decoder->get();
    const std::vector<unsigned char> bytes = AsUnsignedChars(*jpeg);

    // The header first: the size is checked before any memory is reserved for the image.
    if (tj3DecompressHeader(handle, bytes.data(), bytes.size()) != 0) {
        return Refused(DecoderFailure(handle, "the header"));
    }
    // A JPEG that ends before its first scan has only tables, and the decoder does not refuse it: it gives no
    // size.
    const int jpegWidth = tj3Get(handle, TJPARAM_JPEGWIDTH);
    const int jpegHeight = tj3Get(handle, TJPARAM_JPEGHEIGHT);
    if (jpegWidth < 1 || jpegHeight < 1) {
        return Refused("the JPEG has no image, only tables");
    }
    if (auto colors = CheckColors(tj3Get(handle, TJPARAM_COLORSPACE)); !colors) {
        return Refused(std::move(colors.error().message));
    }
    const TextureSize size{.width = static_cast<std::uint32_t>(jpegWidth),
                           .height = static_cast<std::uint32_t>(jpegHeight)};
    if (auto width = CheckTextureSide(size.width, "width", markScale); !width) {
        return tl::unexpected(width.error());
    }
    if (auto height = CheckTextureSide(size.height, "height", markScale); !height) {
        return tl::unexpected(height.error());
    }

    // At most 4,096 × 4,096 pixels, which fits in an int. The decoder also refuses to read more pixels than
    // the header gave.
    const std::size_t pixelCount = static_cast<std::size_t>(size.width) * size.height;
    if (tj3Set(handle, TJPARAM_MAXPIXELS, static_cast<int>(pixelCount)) != 0) {
        return Refused(std::string("could not set the limit of pixels of the JPEG decoder: ") +
                       tj3GetErrorStr(handle));
    }
    std::vector<unsigned char> decoded(pixelCount * kBytesPerDecodedPixel);
    if (tj3Decompress8(handle, bytes.data(), bytes.size(), decoded.data(), 0, TJPF_RGB) != 0) {
        return Refused(DecoderFailure(handle, "the image"));
    }

    // The rows of a JPEG already come from the top one down ("Sentido do U e do V"). The texture has no alpha
    // channel, and so no cutout.
    SourceTexture texture = EnlargedTexture(size, markScale, kOpaqueBorder);
    std::size_t at = 0;
    for (std::uint32_t y = 0; y < size.height; ++y) {
        for (std::uint32_t x = 0; x < size.width; ++x) {
            texture.image.At(x, y) =
                Rgba8{.r = decoded[at], .g = decoded[at + 1], .b = decoded[at + 2], .a = kOpaqueAlpha};
            at += kBytesPerDecodedPixel;
        }
    }
    return texture;
}

} // namespace muimport::formats
