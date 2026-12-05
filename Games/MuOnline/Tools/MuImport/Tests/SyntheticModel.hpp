#pragma once

// The synthetic model of the knowledge center (docs/specs/formatos/modelos-bmd.md, "Modelo sintético
// completo"), built field by field from its description, with no data of the game: a mesh of one triangle,
// two actions (the second with the root locked) and two bones (the second a dummy). Every padding and every
// field the description does not name is 0, and the texts have 32 bytes, completed with zeros. The knowledge
// center gives the size and the SHA-256 of the body and of its files in each version, which the tests check.

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string_view>
#include <vector>

#include "MuImport/Formats/Crypto/MapCipher.hpp"
#include "MuImport/Formats/Model/ModelFile.hpp"
#include "Nexum/Core/ByteWriter.hpp"

namespace muimport::tests {

inline constexpr std::size_t kSyntheticBodySize = 398;

namespace synthetic {

// A text of 32 bytes, completed with zeros.
inline void WriteText(nexum::core::ByteWriter& writer, std::string_view text) {
    std::array<std::byte, 32> field{};
    for (std::size_t index = 0; index < text.size() && index < field.size(); ++index) {
        field[index] = static_cast<std::byte>(text[index]);
    }
    writer.WriteBytes(field);
}

inline void WriteFloats(nexum::core::ByteWriter& writer, std::initializer_list<float> values) {
    for (const float value : values) {
        writer.WriteFloat(value);
    }
}

inline void WriteShorts(nexum::core::ByteWriter& writer, std::initializer_list<std::int16_t> values) {
    for (const std::int16_t value : values) {
        writer.Write(value);
    }
}

inline void WriteZeros(nexum::core::ByteWriter& writer, std::size_t count) {
    for (std::size_t index = 0; index < count; ++index) {
        writer.Write(std::uint8_t{0});
    }
}

// The mesh: 3 vertices, 1 normal, 3 UVs, 1 triangle and the texture 0; then each part and the name of the
// texture.
inline void WriteMesh(nexum::core::ByteWriter& writer) {
    WriteShorts(writer, {3, 1, 3, 1, 0});
    // The vertices: the bone 0, the padding and the position.
    for (const auto& position :
         {std::array{0.0F, 0.0F, 0.0F}, std::array{1.0F, 0.0F, 0.0F}, std::array{0.0F, 1.0F, 0.0F}}) {
        WriteShorts(writer, {0, 0});
        WriteFloats(writer, {position[0], position[1], position[2]});
    }
    // The normal: the bone 0, the padding, the normal, the bound vertex 0 and the padding.
    WriteShorts(writer, {0, 0});
    WriteFloats(writer, {0.0F, 0.0F, 1.0F});
    WriteShorts(writer, {0, 0});
    // The UVs.
    WriteFloats(writer, {0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 1.0F});
    // The triangle, 64 bytes: 3 corners and the padding, the 4 indices of the vertices, of the normals and of
    // the UVs, and 38 bytes the reading skips.
    writer.Write(std::int8_t{3});
    writer.Write(std::uint8_t{0});
    WriteShorts(writer, {0, 1, 2, 0, 0, 0, 0, 0, 0, 1, 2, 0});
    WriteZeros(writer, 38);
    WriteText(writer, "tri_R.jpg");
}

// The actions: both with 2 keys; the second locks the root and carries its 6 floats of 9, which the reading
// skips.
inline void WriteActions(nexum::core::ByteWriter& writer) {
    writer.Write(std::int16_t{2});
    writer.Write(std::uint8_t{0});
    writer.Write(std::int16_t{2});
    writer.Write(std::uint8_t{1});
    WriteFloats(writer, {9.0F, 9.0F, 9.0F, 9.0F, 9.0F, 9.0F});
}

// The bone 0, "raiz", without a parent, with the positions and then the rotations of the keys of each action;
// the bone 1 is a dummy, and ends at its first byte.
inline void WriteBones(nexum::core::ByteWriter& writer) {
    writer.Write(std::int8_t{0});
    WriteText(writer, "raiz");
    writer.Write(std::int16_t{-1});
    WriteFloats(writer, {0.0F, 0.0F, 0.0F, 0.0F, 2.0F, 0.0F});
    WriteFloats(writer, {0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.5F});
    WriteFloats(writer, {1.0F, 0.0F, 0.0F, 1.0F, 2.0F, 0.0F});
    WriteFloats(writer, {0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.5F});
    writer.Write(std::int8_t{1});
}

inline void WriteStart(nexum::core::ByteWriter& writer, std::uint8_t version) {
    writer.WriteBytes(std::as_bytes(std::span(std::string_view("BMD"))));
    writer.Write(version);
}

} // namespace synthetic

// The body, 398 bytes: the header (the name "teste", 1 mesh, 2 bones and 2 actions), the mesh, the actions
// from the byte 236 and the bones from the byte 266.
[[nodiscard]] inline std::vector<std::byte> SyntheticModelBody() {
    nexum::core::ByteWriter writer;
    synthetic::WriteText(writer, "teste");
    synthetic::WriteShorts(writer, {1, 2, 2});
    synthetic::WriteMesh(writer);
    synthetic::WriteActions(writer);
    synthetic::WriteBones(writer);
    return writer.TakeBytes();
}

// A file of version 0x0A: the mark, the version and the body.
[[nodiscard]] inline std::vector<std::byte> PlainModelFile(std::span<const std::byte> body) {
    nexum::core::ByteWriter writer;
    synthetic::WriteStart(writer, formats::kPlainModelVersion);
    writer.WriteBytes(body);
    return writer.TakeBytes();
}

// A file of version 0x0C: the mark, the version, the size of the encrypted data and the body encrypted with
// the map cipher. `size` is written as given, so a test can give one that does not match the body.
[[nodiscard]] inline std::vector<std::byte> MapCipherModelFile(std::span<const std::byte> body,
                                                               std::int32_t size) {
    std::vector<std::byte> encrypted(body.begin(), body.end());
    formats::EncryptMapCipher(encrypted);
    nexum::core::ByteWriter writer;
    synthetic::WriteStart(writer, formats::kMapCipherModelVersion);
    writer.Write(size);
    writer.WriteBytes(encrypted);
    return writer.TakeBytes();
}

[[nodiscard]] inline std::vector<std::byte> MapCipherModelFile(std::span<const std::byte> body) {
    return MapCipherModelFile(body, static_cast<std::int32_t>(body.size()));
}

} // namespace muimport::tests
