#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "ModelLayout.hpp"
#include "ModelRules.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Core/ByteReader.hpp"
#include "Text.hpp"

namespace nexum::assets {

namespace {

using core::ByteReader;
using core::MakeError;
using core::Result;
namespace layout = model_layout;

// "0x02".
[[nodiscard]] std::string Hex(std::uint8_t value) {
    constexpr std::string_view kDigits = "0123456789ABCDEF";
    return std::string("0x") + kDigits[static_cast<std::size_t>(value >> 4U)] +
           kDigits[static_cast<std::size_t>(value & 0x0FU)];
}

// The numbers. The values that follow a count are read only after the count was checked against the bytes
// that are left, so their reading never fails, and they are named only by their kind.

template <std::size_t Count>
[[nodiscard]] Result<std::array<float, Count>> ReadFloats(ByteReader& reader, std::string_view what) {
    std::array<float, Count> values{};
    for (float& value : values) {
        const auto read = reader.ReadFloat(what);
        if (!read) {
            return tl::unexpected(read.error());
        }
        value = *read;
    }
    return values;
}

[[nodiscard]] Result<core::Vec3> ReadVec3(ByteReader& reader, std::string_view what) {
    return ReadFloats<3>(reader, what).map([](const auto& values) {
        return core::Vec3{values[0], values[1], values[2]};
    });
}

[[nodiscard]] Result<core::Quat> ReadQuat(ByteReader& reader, std::string_view what) {
    return ReadFloats<4>(reader, what).map([](const auto& values) {
        return core::Quat{values[0], values[1], values[2], values[3]};
    });
}

// `count` values, each read by `readOne`, at the end of `values`.
template <typename Value, typename ReadOne>
[[nodiscard]] Result<void> ReadMany(ByteReader& reader, std::size_t count, std::vector<Value>& values,
                                    ReadOne readOne) {
    for (std::size_t index = 0; index < count; ++index) {
        auto value = readOne(reader);
        if (!value) {
            return tl::unexpected(value.error());
        }
        values.push_back(std::move(*value));
    }
    return {};
}

// The options of a bone or of a clip, with every bit other than the known ones at 0.
[[nodiscard]] Result<std::uint8_t> ReadOptions(ByteReader& reader, const std::string& owner,
                                               std::uint8_t known) {
    const auto options = reader.Read<std::uint8_t>("the options of " + owner);
    if (!options) {
        return tl::unexpected(options.error());
    }
    const auto reserved = static_cast<std::uint8_t>(*options & ~known);
    if (reserved != 0) {
        return MakeError(owner + " sets the reserved bits " + Hex(reserved) + " of its options");
    }
    return *options;
}

// A count read from the data, checked against the bytes that are left before any memory is asked for it.
template <typename Count>
[[nodiscard]] Result<std::size_t> ReadCount(ByteReader& reader, std::string_view what, std::size_t itemSize,
                                            std::string_view items) {
    const auto count = reader.Read<Count>(what);
    if (!count) {
        return tl::unexpected(count.error());
    }
    if (auto fits = reader.CheckFits(*count, itemSize, items); !fits) {
        return tl::unexpected(fits.error());
    }
    return std::size_t{*count};
}

// The header.

[[nodiscard]] Result<void> ReadVersions(ByteReader& reader, Model& model) {
    const auto format = reader.Read<std::uint16_t>("the format version");
    if (!format) {
        return tl::unexpected(format.error());
    }
    if (*format != kModelFormatVersion) {
        return MakeError("the format version " + std::to_string(*format) +
                         " is unknown: this Nexum reads the version " + std::to_string(kModelFormatVersion));
    }
    const auto reserved = reader.Read<std::uint16_t>("the reserved field of the header");
    if (!reserved) {
        return tl::unexpected(reserved.error());
    }
    if (*reserved != 0) {
        return MakeError("the reserved field of the header is " + std::to_string(*reserved) + ", not 0");
    }
    const auto conversion = reader.Read<std::uint32_t>("the conversion version");
    if (!conversion) {
        return tl::unexpected(conversion.error());
    }
    model.conversionVersion = *conversion;
    return {};
}

[[nodiscard]] Result<void> ReadHeader(ByteReader& reader, Model& model) {
    const auto mark = reader.ReadBytes(layout::kMark.size(), "the mark");
    if (!mark || !std::ranges::equal(*mark, layout::kMark)) {
        return MakeError("the data does not start with the mark NXMODEL");
    }
    if (auto versions = ReadVersions(reader, model); !versions) {
        return versions;
    }
    const auto source = reader.ReadBytes(model.source.bytes.size(), "the SHA-256 of the source");
    if (!source) {
        return tl::unexpected(source.error());
    }
    std::ranges::copy(*source, model.source.bytes.begin());
    const auto blocks = reader.Read<std::uint32_t>("the block count");
    if (!blocks) {
        return tl::unexpected(blocks.error());
    }
    if (*blocks != layout::kBlockCount) {
        return MakeError("the header declares " + std::to_string(*blocks) + " blocks, not " +
                         std::to_string(layout::kBlockCount));
    }
    return {};
}

// SKEL.

[[nodiscard]] Result<ModelBone> ReadBone(ByteReader& reader, std::size_t index) {
    const std::string name = "bone " + std::to_string(index);
    const auto options = ReadOptions(reader, name, layout::kEmptyBone);
    if (!options) {
        return tl::unexpected(options.error());
    }
    const auto parent = reader.Read<std::int16_t>("the parent of " + name);
    if (!parent) {
        return tl::unexpected(parent.error());
    }
    auto text = ReadShortText(reader, "the name of " + name);
    if (!text) {
        return tl::unexpected(text.error());
    }
    return ModelBone{
        .name = std::move(*text), .parent = *parent, .empty = (*options & layout::kEmptyBone) != 0};
}

[[nodiscard]] Result<void> ReadSkeleton(ByteReader& reader, Model& model) {
    const auto count = reader.Read<std::uint16_t>("the bone count");
    if (!count) {
        return tl::unexpected(count.error());
    }
    if (std::size_t{*count} > kMostModelBones) {
        return tl::unexpected(TooMany("the model", *count, "bones", kMostModelBones));
    }
    if (auto fits = reader.CheckFits(*count, layout::kSmallestBone, "the bones"); !fits) {
        return fits;
    }
    model.bones.reserve(*count);
    std::size_t index = 0;
    return ReadMany(reader, *count, model.bones,
                    [&index](ByteReader& from) { return ReadBone(from, index++); });
}

// CLIP.

[[nodiscard]] Result<void> ReadTrack(ByteReader& reader, std::size_t keyCount, ModelClip& clip) {
    const auto readPosition = [](ByteReader& from) { return ReadVec3(from, "the keys"); };
    const auto readRotation = [](ByteReader& from) { return ReadQuat(from, "the keys"); };
    if (auto positions = ReadMany(reader, keyCount, clip.positions, readPosition); !positions) {
        return positions;
    }
    if (auto rotations = ReadMany(reader, keyCount, clip.rotations, readRotation); !rotations) {
        return rotations;
    }
    return ReadMany(reader, keyCount, clip.eulerAngles, readPosition);
}

[[nodiscard]] Result<ModelClip> ReadClip(ByteReader& reader, std::size_t index, std::size_t animated) {
    const std::string name = "clip " + std::to_string(index);
    const auto options = ReadOptions(reader, name, layout::kLockRootXY);
    if (!options) {
        return tl::unexpected(options.error());
    }
    const auto keyCount = reader.Read<std::uint16_t>("the key count of " + name);
    if (!keyCount) {
        return tl::unexpected(keyCount.error());
    }
    const std::size_t keys = animated * std::size_t{*keyCount};
    if (auto fits = reader.CheckFits(keys, layout::kKeySize, "the keys of " + name); !fits) {
        return tl::unexpected(fits.error());
    }
    ModelClip clip;
    clip.lockRootXY = (*options & layout::kLockRootXY) != 0;
    clip.keyCount = *keyCount;
    clip.positions.reserve(keys);
    clip.rotations.reserve(keys);
    clip.eulerAngles.reserve(keys);
    for (std::size_t track = 0; track < animated; ++track) {
        if (auto read = ReadTrack(reader, *keyCount, clip); !read) {
            return tl::unexpected(read.error());
        }
    }
    return clip;
}

[[nodiscard]] Result<void> ReadClips(ByteReader& reader, Model& model) {
    const auto count = ReadCount<std::uint16_t>(reader, "the clip count", layout::kClipHeader, "the clips");
    if (!count) {
        return tl::unexpected(count.error());
    }
    model.clips.reserve(*count);
    const std::size_t animated = AnimatedBoneCount(model);
    std::size_t index = 0;
    return ReadMany(reader, *count, model.clips,
                    [&index, animated](ByteReader& from) { return ReadClip(from, index++, animated); });
}

// MATL.

[[nodiscard]] Result<ModelMaterial> ReadMaterial(ByteReader& reader, std::size_t index) {
    const std::string name = "material " + std::to_string(index);
    const auto tags = reader.Read<std::uint32_t>("the tags of " + name);
    if (!tags) {
        return tl::unexpected(tags.error());
    }
    auto texture = ReadShortText(reader, "the texture of " + name);
    if (!texture) {
        return tl::unexpected(texture.error());
    }
    return ModelMaterial{.texture = std::move(*texture), .tags = *tags};
}

[[nodiscard]] Result<void> ReadMaterials(ByteReader& reader, Model& model) {
    const auto count =
        ReadCount<std::uint16_t>(reader, "the material count", layout::kSmallestMaterial, "the materials");
    if (!count) {
        return tl::unexpected(count.error());
    }
    model.materials.reserve(*count);
    std::size_t index = 0;
    return ReadMany(reader, *count, model.materials,
                    [&index](ByteReader& from) { return ReadMaterial(from, index++); });
}

// MESH.

[[nodiscard]] Result<ModelVertex> ReadVertex(ByteReader& reader) {
    constexpr std::string_view kWhat = "the vertices";
    // The position, the normal, and U and V.
    const auto floats = ReadFloats<8>(reader, kWhat);
    if (!floats) {
        return tl::unexpected(floats.error());
    }
    const auto positionBone = reader.Read<std::uint16_t>(kWhat);
    if (!positionBone) {
        return tl::unexpected(positionBone.error());
    }
    const auto normalBone = reader.Read<std::uint16_t>(kWhat);
    if (!normalBone) {
        return tl::unexpected(normalBone.error());
    }
    const std::array<float, 8>& values = *floats;
    return ModelVertex{.position = core::Vec3{values[0], values[1], values[2]},
                       .normal = core::Vec3{values[3], values[4], values[5]},
                       .uv = core::Vec2{values[6], values[7]},
                       .positionBone = *positionBone,
                       .normalBone = *normalBone};
}

// The vertices and then the indices of a mesh, each count checked against the bytes that are left.
[[nodiscard]] Result<void> ReadMeshContent(ByteReader& reader, const std::string& name,
                                           std::size_t vertexCount, std::size_t indexCount, ModelMesh& mesh) {
    if (auto fits = reader.CheckFits(vertexCount, layout::kVertexSize, "the vertices of " + name); !fits) {
        return fits;
    }
    mesh.vertices.reserve(vertexCount);
    if (auto vertices = ReadMany(reader, vertexCount, mesh.vertices, ReadVertex); !vertices) {
        return vertices;
    }
    if (auto fits = reader.CheckFits(indexCount, layout::kIndexSize, "the indices of " + name); !fits) {
        return fits;
    }
    mesh.indices.reserve(indexCount);
    return ReadMany(reader, indexCount, mesh.indices,
                    [](ByteReader& from) { return from.Read<std::uint32_t>("the indices"); });
}

[[nodiscard]] Result<ModelMesh> ReadMesh(ByteReader& reader, std::size_t index) {
    const std::string name = "mesh " + std::to_string(index);
    const auto material = reader.Read<std::uint16_t>("the material of " + name);
    if (!material) {
        return tl::unexpected(material.error());
    }
    const auto vertexCount = reader.Read<std::uint32_t>("the vertex count of " + name);
    if (!vertexCount) {
        return tl::unexpected(vertexCount.error());
    }
    const auto indexCount = reader.Read<std::uint32_t>("the index count of " + name);
    if (!indexCount) {
        return tl::unexpected(indexCount.error());
    }
    ModelMesh mesh;
    mesh.material = *material;
    if (auto content = ReadMeshContent(reader, name, *vertexCount, *indexCount, mesh); !content) {
        return tl::unexpected(content.error());
    }
    return mesh;
}

[[nodiscard]] Result<void> ReadMeshes(ByteReader& reader, Model& model) {
    const auto count = ReadCount<std::uint16_t>(reader, "the mesh count", layout::kMeshHeader, "the meshes");
    if (!count) {
        return tl::unexpected(count.error());
    }
    model.meshes.reserve(*count);
    std::size_t index = 0;
    return ReadMany(reader, *count, model.meshes,
                    [&index](ByteReader& from) { return ReadMesh(from, index++); });
}

// The blocks.

using ContentReader = Result<void> (*)(ByteReader&, Model&);

// The type, the size and the content of a block, which ends exactly at its size. A reason found inside the
// block says which block it is.
[[nodiscard]] Result<void> ReadBlock(ByteReader& reader, std::string_view type, ContentReader readContent,
                                     Model& model) {
    const std::size_t start = reader.Offset();
    const std::string name = "the block " + std::string(type);
    const auto read = reader.ReadBytes(layout::kBlockTypeSize, "the type of " + name);
    if (!read) {
        return tl::unexpected(read.error());
    }
    if (!std::ranges::equal(*read, std::as_bytes(std::span(type)))) {
        return MakeError("the block at byte " + std::to_string(start) + " is not " + std::string(type));
    }
    const auto size = reader.Read<std::uint32_t>("the size of " + name);
    if (!size) {
        return tl::unexpected(size.error());
    }
    auto part = reader.ReadPart(*size, name);
    if (!part) {
        return tl::unexpected(part.error());
    }
    auto content = readContent(*part, model);
    if (content) {
        content = part->CheckEnd();
    }
    if (!content) {
        return MakeError("in " + name + ", " + content.error().message);
    }
    return {};
}

constexpr std::array<ContentReader, layout::kBlockCount> kContentReaders{ReadSkeleton, ReadClips,
                                                                         ReadMaterials, ReadMeshes};

} // namespace

Result<Model> ParseModel(std::span<const std::byte> bytes) {
    ByteReader reader(bytes);
    Model model;
    if (auto header = ReadHeader(reader, model); !header) {
        return tl::unexpected(header.error());
    }
    for (std::size_t index = 0; index < kContentReaders.size(); ++index) {
        if (auto block = ReadBlock(reader, layout::kBlockTypes[index], kContentReaders[index], model);
            !block) {
            return tl::unexpected(block.error());
        }
    }
    if (auto end = reader.CheckEnd(); !end) {
        return tl::unexpected(end.error());
    }
    if (auto rules = CheckModel(model); !rules) {
        return tl::unexpected(rules.error());
    }
    return model;
}

// The mark, the format version, the reserved field, the conversion version, the SHA-256 of the source and
// the block count.
static_assert(kModelHeaderSize ==
              layout::kMark.size() + 2 + 2 + 4 + std::tuple_size_v<decltype(core::Sha256Digest::bytes)> + 4);

Result<Origin> ParseModelOrigin(std::span<const std::byte> start) {
    ByteReader reader(start);
    Model model;
    if (auto header = ReadHeader(reader, model); !header) {
        return tl::unexpected(header.error());
    }
    return Origin{.conversionVersion = model.conversionVersion, .source = model.source};
}

} // namespace nexum::assets
