#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Nexum/Assets/Texture.hpp"
#include "Nexum/Core/ByteReader.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "TextureLayout.hpp"
#include "TextureRules.hpp"

namespace nexum::assets {

namespace {

using core::ByteReader;
using core::MakeError;
using core::Result;
namespace layout = texture_layout;

// "0x0000005C" with 8 digits, "0x0004" with 4.
[[nodiscard]] std::string Hex(std::uint32_t value, std::size_t digits) {
    constexpr std::string_view kDigits = "0123456789ABCDEF";
    std::string text = "0x";
    for (std::size_t digit = digits; digit > 0; --digit) {
        text += kDigits[(value >> ((digit - 1) * 4U)) & 0x0FU];
    }
    return text;
}

// A field with a single value in the subset: "the levelCount is 2, not 1".
template <typename Value>
[[nodiscard]] Result<void> Expect(ByteReader& reader, const layout::FixedField<Value>& field) {
    const auto value = reader.Read<Value>(field.name);
    if (!value) {
        return tl::unexpected(value.error());
    }
    if (*value != field.value) {
        return MakeError(std::string(field.name) + " is " + std::to_string(*value) + ", not " +
                         std::to_string(field.value));
    }
    return {};
}

template <typename Value, std::size_t Count>
[[nodiscard]] Result<void> ExpectAll(ByteReader& reader,
                                     const std::array<layout::FixedField<Value>, Count>& fields) {
    for (const layout::FixedField<Value>& field : fields) {
        if (auto read = Expect(reader, field); !read) {
            return read;
        }
    }
    return {};
}

// The header, the index and the level index. Gives the size of the image, which is checked before the size of
// its pixels is worked out.
[[nodiscard]] Result<TextureSize> ReadHeader(ByteReader& reader) {
    const auto identifier = reader.ReadBytes(layout::kIdentifier.size(), "the identifier");
    if (!identifier || !std::ranges::equal(*identifier, layout::kIdentifier)) {
        return MakeError("the data does not start with the identifier of KTX 2.0");
    }
    if (auto format = ExpectAll(reader, layout::kFormatFields); !format) {
        return tl::unexpected(format.error());
    }
    const auto width = reader.Read<std::uint32_t>("the pixelWidth");
    if (!width) {
        return tl::unexpected(width.error());
    }
    const auto height = reader.Read<std::uint32_t>("the pixelHeight");
    if (!height) {
        return tl::unexpected(height.error());
    }
    if (auto sides = CheckImageSides(*width, *height); !sides) {
        return tl::unexpected(sides.error());
    }
    const std::uint64_t pixelBytes = layout::PixelBytes(*width, *height);
    const std::array levelFields{
        layout::kLevelOffset, layout::FixedField<std::uint64_t>{layout::kLevelLength, pixelBytes},
        layout::FixedField<std::uint64_t>{layout::kLevelUncompressedLength, pixelBytes}};
    auto rest = ExpectAll(reader, layout::kShapeAndIndexFields);
    if (rest) {
        rest = ExpectAll(reader, layout::kGlobalDataFields);
    }
    if (rest) {
        rest = ExpectAll(reader, levelFields);
    }
    if (!rest) {
        return tl::unexpected(rest.error());
    }
    return TextureSize{.width = *width, .height = *height};
}

// The data format descriptor, word by word.
[[nodiscard]] Result<void> ReadDescriptor(ByteReader& reader) {
    auto part = reader.ReadPart(layout::kDescriptorLength, "the data format descriptor");
    if (!part) {
        return tl::unexpected(part.error());
    }
    for (std::size_t index = 0; index < layout::kDescriptorWords.size(); ++index) {
        const layout::FixedField<std::uint32_t>& word = layout::kDescriptorWords[index];
        const auto value = part->Read<std::uint32_t>(word.name);
        if (!value) {
            return tl::unexpected(value.error());
        }
        if (*value != word.value) {
            return MakeError("in the data format descriptor, word " + std::to_string(index) + " (" +
                             std::string(word.name) + ") is " + Hex(*value, 8) + ", not " +
                             Hex(word.value, 8));
        }
    }
    return part->CheckEnd();
}

// The key/value data. The reasons found inside it start with "in the key/value data, ".

// Whether the bytes are the text and its NUL.
[[nodiscard]] bool IsText(std::span<const std::byte> bytes, std::string_view text) noexcept {
    return bytes.size() == text.size() + 1 &&
           std::ranges::equal(bytes.first(text.size()), std::as_bytes(std::span(text))) &&
           bytes.back() == std::byte{0};
}

// The size and the key of an entry. The key is checked first, so an entry out of its place is named as such.
[[nodiscard]] Result<void> ReadEntryStart(ByteReader& reader, std::size_t index, std::string_view key,
                                          std::size_t size) {
    const std::string entry = "entry " + std::to_string(index);
    const auto read = reader.Read<std::uint32_t>("the size of " + entry);
    if (!read) {
        return tl::unexpected(read.error());
    }
    const auto bytes = reader.ReadBytes(key.size() + 1, "the key of " + entry);
    if (!bytes || !IsText(*bytes, key)) {
        return MakeError(entry + " is not " + std::string(key));
    }
    if (*read != size) {
        return MakeError("the entry " + std::string(key) + " has " + std::to_string(*read) + " bytes, not " +
                         std::to_string(size));
    }
    return {};
}

[[nodiscard]] Result<void> ReadPadding(ByteReader& reader, std::string_view key, std::size_t entrySize) {
    const std::string name = "the padding after " + std::string(key);
    const auto bytes = reader.ReadBytes(layout::PaddingAfter(entrySize), name);
    if (!bytes) {
        return tl::unexpected(bytes.error());
    }
    if (!std::ranges::all_of(*bytes, [](std::byte unit) { return unit == std::byte{0}; })) {
        return MakeError(name + " is not zero");
    }
    return {};
}

[[nodiscard]] Result<void> ReadTextEntry(ByteReader& reader, std::size_t index,
                                         const layout::TextEntry& entry) {
    const std::size_t size = layout::EntrySize(entry.key, entry.value.size() + 1);
    if (auto start = ReadEntryStart(reader, index, entry.key, size); !start) {
        return start;
    }
    const auto value = reader.ReadBytes(entry.value.size() + 1, "the value of " + std::string(entry.key));
    if (!value || !IsText(*value, entry.value)) {
        return MakeError("the value of " + std::string(entry.key) + " is not " + std::string(entry.value));
    }
    return ReadPadding(reader, entry.key, size);
}

// The data version and the options of NexumTexture.
[[nodiscard]] Result<void> ReadTextureVersionAndOptions(ByteReader& reader, Texture& texture) {
    const auto version = reader.Read<std::uint16_t>("the data version of NexumTexture");
    if (!version) {
        return tl::unexpected(version.error());
    }
    if (*version != kTextureDataVersion) {
        return MakeError("the data version " + std::to_string(*version) +
                         " of NexumTexture is unknown: this Nexum reads the version " +
                         std::to_string(kTextureDataVersion));
    }
    const auto options = reader.Read<std::uint16_t>("the options of NexumTexture");
    if (!options) {
        return tl::unexpected(options.error());
    }
    const auto reserved = static_cast<std::uint16_t>(*options & ~(layout::kHasAlpha | layout::kCutout));
    if (reserved != 0) {
        return MakeError("NexumTexture sets the reserved bits " + Hex(reserved, 4) + " of its options");
    }
    texture.hasAlpha = (*options & layout::kHasAlpha) != 0;
    texture.cutout = (*options & layout::kCutout) != 0;
    return {};
}

[[nodiscard]] Result<TextureSize> ReadSize(ByteReader& reader, std::string_view name) {
    const auto width = reader.Read<std::uint32_t>("the width of the " + std::string(name) + " size");
    if (!width) {
        return tl::unexpected(width.error());
    }
    const auto height = reader.Read<std::uint32_t>("the height of the " + std::string(name) + " size");
    if (!height) {
        return tl::unexpected(height.error());
    }
    return TextureSize{.width = *width, .height = *height};
}

// The value of NexumTexture after its options: the sizes, the conversion version and the SHA-256 of the
// source.
[[nodiscard]] Result<void> ReadTextureSource(ByteReader& reader, Texture& texture) {
    const auto original = ReadSize(reader, "original");
    if (!original) {
        return tl::unexpected(original.error());
    }
    const auto logical = ReadSize(reader, "logical");
    if (!logical) {
        return tl::unexpected(logical.error());
    }
    const auto conversion = reader.Read<std::uint32_t>("the conversion version");
    if (!conversion) {
        return tl::unexpected(conversion.error());
    }
    const auto source = reader.ReadBytes(texture.source.bytes.size(), "the SHA-256 of the source");
    if (!source) {
        return tl::unexpected(source.error());
    }
    texture.original = *original;
    texture.logical = *logical;
    texture.conversionVersion = *conversion;
    std::ranges::copy(*source, texture.source.bytes.begin());
    return {};
}

[[nodiscard]] Result<void> ReadTextureEntry(ByteReader& reader, std::size_t index, Texture& texture) {
    const std::size_t size = layout::EntrySize(layout::kTextureKey, layout::kTextureValueSize);
    auto read = ReadEntryStart(reader, index, layout::kTextureKey, size);
    if (read) {
        read = ReadTextureVersionAndOptions(reader, texture);
    }
    if (read) {
        read = ReadTextureSource(reader, texture);
    }
    if (read) {
        read = ReadPadding(reader, layout::kTextureKey, size);
    }
    return read;
}

[[nodiscard]] Result<void> ReadEntries(ByteReader& reader, Texture& texture) {
    for (std::size_t index = 0; index < layout::kTextEntries.size(); ++index) {
        if (auto entry = ReadTextEntry(reader, index, layout::kTextEntries[index]); !entry) {
            return entry;
        }
    }
    return ReadTextureEntry(reader, layout::kTextEntries.size(), texture);
}

[[nodiscard]] Result<void> ReadKeyValueData(ByteReader& reader, Texture& texture) {
    auto part = reader.ReadPart(layout::kKeyValueLength, "the key/value data");
    if (!part) {
        return tl::unexpected(part.error());
    }
    auto read = ReadEntries(*part, texture);
    if (read) {
        read = part->CheckEnd();
    }
    if (!read) {
        return MakeError("in the key/value data, " + read.error().message);
    }
    return {};
}

// The pixels, which must all be in the data before any memory is asked for them.
[[nodiscard]] Result<core::Image> ReadPixels(ByteReader& reader, const TextureSize& size) {
    const auto bytes =
        reader.ReadBytes(static_cast<std::size_t>(layout::PixelBytes(size.width, size.height)), "the pixels");
    if (!bytes) {
        return tl::unexpected(bytes.error());
    }
    std::vector<core::Rgba8> pixels(bytes->size() / layout::kBytesPerPixel);
    for (std::size_t index = 0; index < pixels.size(); ++index) {
        const auto pixel = bytes->subspan(index * layout::kBytesPerPixel, layout::kBytesPerPixel);
        pixels[index] = core::Rgba8{.r = std::to_integer<std::uint8_t>(pixel[0]),
                                    .g = std::to_integer<std::uint8_t>(pixel[1]),
                                    .b = std::to_integer<std::uint8_t>(pixel[2]),
                                    .a = std::to_integer<std::uint8_t>(pixel[3])};
    }
    return core::Image::FromPixels(size.width, size.height, std::move(pixels));
}

// Everything before the pixels: the header, the index, the level index, the data format descriptor and the
// key/value data. Gives the size of the image.
[[nodiscard]] Result<TextureSize> ReadBeforePixels(ByteReader& reader, Texture& texture) {
    const auto size = ReadHeader(reader);
    if (!size) {
        return tl::unexpected(size.error());
    }
    if (auto descriptor = ReadDescriptor(reader); !descriptor) {
        return tl::unexpected(descriptor.error());
    }
    if (auto entries = ReadKeyValueData(reader, texture); !entries) {
        return tl::unexpected(entries.error());
    }
    return size;
}

static_assert(kTextureHeaderSize == layout::kPixelsOffset);
static_assert(kTextureHeaderSize == layout::kKeyValueOffset + layout::kKeyValueLength);
static_assert(kLargestTextureFile ==
              layout::kPixelsOffset + layout::PixelBytes(kLargestTextureSide, kLargestTextureSide));

} // namespace

Result<Texture> ParseTexture(std::span<const std::byte> bytes) {
    ByteReader reader(bytes);
    Texture texture;
    const auto size = ReadBeforePixels(reader, texture);
    if (!size) {
        return tl::unexpected(size.error());
    }
    auto image = ReadPixels(reader, *size);
    if (!image) {
        return tl::unexpected(image.error());
    }
    texture.image = std::move(*image);
    if (auto end = reader.CheckEnd(); !end) {
        return tl::unexpected(end.error());
    }
    if (auto rules = CheckTexture(texture); !rules) {
        return tl::unexpected(rules.error());
    }
    return texture;
}

Result<Origin> ParseTextureOrigin(std::span<const std::byte> start) {
    ByteReader reader(start);
    Texture texture;
    if (auto size = ReadBeforePixels(reader, texture); !size) {
        return tl::unexpected(size.error());
    }
    return Origin{.conversionVersion = texture.conversionVersion, .source = texture.source};
}

} // namespace nexum::assets
