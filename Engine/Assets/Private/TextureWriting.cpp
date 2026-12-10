#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "Nexum/Assets/Texture.hpp"
#include "Nexum/Core/ByteWriter.hpp"
#include "TextureLayout.hpp"
#include "TextureRules.hpp"

namespace nexum::assets {

namespace {

using core::ByteWriter;
namespace layout = texture_layout;

template <typename Value, std::size_t Count>
void WriteFields(ByteWriter& writer, const std::array<layout::FixedField<Value>, Count>& fields) {
    for (const layout::FixedField<Value>& field : fields) {
        writer.Write(field.value);
    }
}

// The identifier, the header, the index and the level index.
void WriteHeader(ByteWriter& writer, const core::Image& image) {
    writer.WriteBytes(layout::kIdentifier);
    WriteFields(writer, layout::kFormatFields);
    writer.Write(image.Width());
    writer.Write(image.Height());
    WriteFields(writer, layout::kShapeAndIndexFields);
    WriteFields(writer, layout::kGlobalDataFields);
    const std::uint64_t pixelBytes = layout::PixelBytes(image.Width(), image.Height());
    writer.Write(layout::kLevelOffset.value);
    writer.Write(pixelBytes);
    writer.Write(pixelBytes);
}

// A key or a text value, and its NUL.
void WriteText(ByteWriter& writer, std::string_view text) {
    writer.WriteBytes(std::as_bytes(std::span(text)));
    writer.Write(std::uint8_t{0});
}

void WritePadding(ByteWriter& writer, std::size_t entrySize) {
    for (std::size_t index = 0; index < layout::PaddingAfter(entrySize); ++index) {
        writer.Write(std::uint8_t{0});
    }
}

void WriteTextEntry(ByteWriter& writer, const layout::TextEntry& entry) {
    const std::size_t size = layout::EntrySize(entry.key, entry.value.size() + 1);
    writer.Write(static_cast<std::uint32_t>(size));
    WriteText(writer, entry.key);
    WriteText(writer, entry.value);
    WritePadding(writer, size);
}

void WriteTextureEntry(ByteWriter& writer, const Texture& texture) {
    const std::size_t size = layout::EntrySize(layout::kTextureKey, layout::kTextureValueSize);
    writer.Write(static_cast<std::uint32_t>(size));
    WriteText(writer, layout::kTextureKey);
    writer.Write(kTextureDataVersion);
    writer.Write(static_cast<std::uint16_t>((texture.hasAlpha ? layout::kHasAlpha : 0U) |
                                            (texture.hasHoles ? layout::kHasHoles : 0U)));
    writer.Write(texture.original.width);
    writer.Write(texture.original.height);
    writer.Write(texture.logical.width);
    writer.Write(texture.logical.height);
    writer.Write(texture.conversionVersion);
    writer.WriteBytes(texture.source.bytes);
    WritePadding(writer, size);
}

} // namespace

core::Result<std::vector<std::byte>> WriteTexture(const Texture& texture) {
    if (auto valid = CheckTexture(texture); !valid) {
        return tl::unexpected(valid.error());
    }
    ByteWriter writer;
    WriteHeader(writer, texture.image);
    WriteFields(writer, layout::kDescriptorWords);
    for (const layout::TextEntry& entry : layout::kTextEntries) {
        WriteTextEntry(writer, entry);
    }
    WriteTextureEntry(writer, texture);
    for (const core::Rgba8& pixel : texture.image.Pixels()) {
        writer.Write(pixel.r);
        writer.Write(pixel.g);
        writer.Write(pixel.b);
        writer.Write(pixel.a);
    }
    return writer.TakeBytes();
}

} // namespace nexum::assets
