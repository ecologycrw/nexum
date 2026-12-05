#pragma once

// Writes the body of a model of the original game (.bmd) from a description of the tests, as the knowledge
// center describes the body (docs/specs/formatos/modelos-bmd.md, "Estrutura"), with no data of the game: each
// count is the size of its list, every padding and every byte the reading skips is 0, and the texts have 32
// bytes, completed with zeros. A test that needs another count or another byte changes the bytes after they
// are written.

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "Nexum/Core/ByteWriter.hpp"
#include "SyntheticModel.hpp"

namespace muimport::tests {

// A vertex or a normal: its bone and its 3 floats.
struct BodyPoint {
    std::int16_t bone = 0;
    std::array<float, 3> values{};
};

// The 4 indices of each kind, of which the reading keeps the first 3.
struct BodyTriangle {
    std::int8_t corners = 3;
    std::array<std::int16_t, 4> vertices{};
    std::array<std::int16_t, 4> normals{};
    std::array<std::int16_t, 4> uvs{};
};

struct BodyMesh {
    std::vector<BodyPoint> vertices;
    std::vector<BodyPoint> normals;
    std::vector<std::array<float, 2>> uvs;
    std::vector<BodyTriangle> triangles;
    std::int16_t texture = 0;
    std::string textureName;
};

// A locked action with keys is followed by the positions of the root, written as zeros.
struct BodyAction {
    std::int16_t keyCount = 0;
    std::uint8_t lock = 0;
};

struct BodyBone {
    bool empty = false;
    std::string name;
    std::int16_t parent = -1;
    // For each action with keys, in order: its positions and then its rotations, 3 floats per key.
    std::vector<float> keys;
};

struct BodyDescription {
    std::string name;
    std::vector<BodyMesh> meshes;
    std::vector<BodyAction> actions;
    std::vector<BodyBone> bones;
};

namespace body {

inline void WriteCount(nexum::core::ByteWriter& writer, std::size_t count) {
    writer.Write(static_cast<std::int16_t>(count));
}

inline void WritePoints(nexum::core::ByteWriter& writer, const std::vector<BodyPoint>& points,
                        std::size_t tail) {
    for (const BodyPoint& point : points) {
        writer.Write(point.bone);
        synthetic::WriteZeros(writer, 2);
        synthetic::WriteFloats(writer, {point.values[0], point.values[1], point.values[2]});
        synthetic::WriteZeros(writer, tail);
    }
}

inline void WriteIndices(nexum::core::ByteWriter& writer, const std::array<std::int16_t, 4>& indices) {
    for (const std::int16_t index : indices) {
        writer.Write(index);
    }
}

inline void WriteMesh(nexum::core::ByteWriter& writer, const BodyMesh& mesh) {
    for (const std::size_t count :
         {mesh.vertices.size(), mesh.normals.size(), mesh.uvs.size(), mesh.triangles.size()}) {
        WriteCount(writer, count);
    }
    writer.Write(mesh.texture);
    WritePoints(writer, mesh.vertices, 0);
    WritePoints(writer, mesh.normals, 4);
    for (const auto& uv : mesh.uvs) {
        synthetic::WriteFloats(writer, {uv[0], uv[1]});
    }
    for (const BodyTriangle& triangle : mesh.triangles) {
        writer.Write(triangle.corners);
        synthetic::WriteZeros(writer, 1);
        WriteIndices(writer, triangle.vertices);
        WriteIndices(writer, triangle.normals);
        WriteIndices(writer, triangle.uvs);
        synthetic::WriteZeros(writer, 38);
    }
    synthetic::WriteText(writer, mesh.textureName);
}

inline void WriteBone(nexum::core::ByteWriter& writer, const BodyBone& bone) {
    writer.Write(static_cast<std::int8_t>(bone.empty ? 1 : 0));
    if (bone.empty) {
        return;
    }
    synthetic::WriteText(writer, bone.name);
    writer.Write(bone.parent);
    for (const float value : bone.keys) {
        writer.WriteFloat(value);
    }
}

} // namespace body

[[nodiscard]] inline std::vector<std::byte> WriteModelBody(const BodyDescription& model) {
    nexum::core::ByteWriter writer;
    synthetic::WriteText(writer, model.name);
    body::WriteCount(writer, model.meshes.size());
    body::WriteCount(writer, model.bones.size());
    body::WriteCount(writer, model.actions.size());
    for (const BodyMesh& mesh : model.meshes) {
        body::WriteMesh(writer, mesh);
    }
    for (const BodyAction& action : model.actions) {
        writer.Write(action.keyCount);
        writer.Write(action.lock);
        if (action.lock != 0 && action.keyCount > 0) {
            synthetic::WriteZeros(writer, static_cast<std::size_t>(action.keyCount) * 12);
        }
    }
    for (const BodyBone& bone : model.bones) {
        body::WriteBone(writer, bone);
    }
    return writer.TakeBytes();
}

} // namespace muimport::tests
