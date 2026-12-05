#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <vector>

#include "ModelLayout.hpp"
#include "ModelRules.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Core/ByteWriter.hpp"
#include "Text.hpp"

namespace nexum::assets {

namespace {

using core::ByteWriter;
namespace layout = model_layout;

constexpr std::size_t kLargestBlock = std::numeric_limits<std::uint32_t>::max();

void WriteVec2(ByteWriter& writer, const core::Vec2& value) {
    writer.WriteFloat(value.x);
    writer.WriteFloat(value.y);
}

void WriteVec3(ByteWriter& writer, const core::Vec3& value) {
    writer.WriteFloat(value.x);
    writer.WriteFloat(value.y);
    writer.WriteFloat(value.z);
}

void WriteQuat(ByteWriter& writer, const core::Quat& value) {
    writer.WriteFloat(value.x);
    writer.WriteFloat(value.y);
    writer.WriteFloat(value.z);
    writer.WriteFloat(value.w);
}

// The blocks. Each count fits its field: CheckModel passed.

[[nodiscard]] std::vector<std::byte> EncodeSkeleton(const Model& model) {
    ByteWriter writer;
    writer.Write(static_cast<std::uint16_t>(model.bones.size()));
    for (const ModelBone& bone : model.bones) {
        writer.Write(bone.empty ? layout::kEmptyBone : std::uint8_t{0});
        writer.Write(bone.parent);
        WriteShortText(writer, bone.name);
    }
    return writer.TakeBytes();
}

// For each animated bone, in order: its positions, its rotations and its Euler angles.
void WriteKeys(ByteWriter& writer, const ModelClip& clip, std::size_t animated) {
    const std::size_t keyCount = clip.keyCount;
    for (std::size_t track = 0; track < animated; ++track) {
        const std::size_t first = track * keyCount;
        for (const core::Vec3& position : std::span(clip.positions).subspan(first, keyCount)) {
            WriteVec3(writer, position);
        }
        for (const core::Quat& rotation : std::span(clip.rotations).subspan(first, keyCount)) {
            WriteQuat(writer, rotation);
        }
        for (const core::Vec3& angles : std::span(clip.eulerAngles).subspan(first, keyCount)) {
            WriteVec3(writer, angles);
        }
    }
}

[[nodiscard]] std::vector<std::byte> EncodeClips(const Model& model) {
    const std::size_t animated = AnimatedBoneCount(model);
    ByteWriter writer;
    writer.Write(static_cast<std::uint16_t>(model.clips.size()));
    for (const ModelClip& clip : model.clips) {
        writer.Write(clip.lockRootXY ? layout::kLockRootXY : std::uint8_t{0});
        writer.Write(clip.keyCount);
        WriteKeys(writer, clip, animated);
    }
    return writer.TakeBytes();
}

[[nodiscard]] std::vector<std::byte> EncodeMaterials(const Model& model) {
    ByteWriter writer;
    writer.Write(static_cast<std::uint16_t>(model.materials.size()));
    for (const ModelMaterial& material : model.materials) {
        writer.Write(material.tags);
        WriteShortText(writer, material.texture);
    }
    return writer.TakeBytes();
}

void WriteMesh(ByteWriter& writer, const ModelMesh& mesh) {
    writer.Write(mesh.material);
    writer.Write(static_cast<std::uint32_t>(mesh.vertices.size()));
    writer.Write(static_cast<std::uint32_t>(mesh.indices.size()));
    for (const ModelVertex& vertex : mesh.vertices) {
        WriteVec3(writer, vertex.position);
        WriteVec3(writer, vertex.normal);
        WriteVec2(writer, vertex.uv);
        writer.Write(vertex.positionBone);
        writer.Write(vertex.normalBone);
    }
    for (const std::uint32_t index : mesh.indices) {
        writer.Write(index);
    }
}

[[nodiscard]] std::vector<std::byte> EncodeMeshes(const Model& model) {
    ByteWriter writer;
    writer.Write(static_cast<std::uint16_t>(model.meshes.size()));
    for (const ModelMesh& mesh : model.meshes) {
        WriteMesh(writer, mesh);
    }
    return writer.TakeBytes();
}

void WriteHeader(ByteWriter& writer, const Model& model) {
    writer.WriteBytes(layout::kMark);
    writer.Write(kModelFormatVersion);
    writer.Write(std::uint16_t{0});
    writer.Write(model.conversionVersion);
    writer.WriteBytes(model.source.bytes);
    writer.Write(layout::kBlockCount);
}

} // namespace

core::Result<std::vector<std::byte>> WriteModel(const Model& model) {
    if (auto valid = CheckModel(model); !valid) {
        return tl::unexpected(valid.error());
    }
    const std::array<std::vector<std::byte>, layout::kBlockCount> blocks{
        EncodeSkeleton(model), EncodeClips(model), EncodeMaterials(model), EncodeMeshes(model)};
    ByteWriter writer;
    WriteHeader(writer, model);
    for (std::size_t index = 0; index < blocks.size(); ++index) {
        const std::string_view type = layout::kBlockTypes[index];
        if (blocks[index].size() > kLargestBlock) {
            return core::MakeError("the block " + std::string(type) + " has " +
                                   std::to_string(blocks[index].size()) + " bytes, more than " +
                                   std::to_string(kLargestBlock));
        }
        writer.WriteBytes(std::as_bytes(std::span(type)));
        writer.Write(static_cast<std::uint32_t>(blocks[index].size()));
        writer.WriteBytes(blocks[index]);
    }
    return writer.TakeBytes();
}

} // namespace nexum::assets
