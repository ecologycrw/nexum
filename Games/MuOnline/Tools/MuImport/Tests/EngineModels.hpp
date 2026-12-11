#pragma once

// Models of the engine for the tests of the pose and of the glTF (CA-07 and CA-13 of slice 3): the pose of
// three bones and the synthetic model of the knowledge center, made through the conversion as a file would
// give them, the pieces to write other models by hand, and textures of the engine. All of them content of the
// Nexum's own.

#include <cstdint>
#include <numbers>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "MuImport/Convert/ModelConversion.hpp"
#include "MuImport/Formats/Model/SourceModel.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Assets/Texture.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Core/Sha256.hpp"
#include "SyntheticModel.hpp"

namespace muimport::tests {

[[nodiscard]] inline nexum::assets::ModelVertex Vertex(nexum::core::Vec3 position, std::uint16_t positionBone,
                                                       nexum::core::Vec3 normal, std::uint16_t normalBone) {
    nexum::assets::ModelVertex vertex;
    vertex.position = position;
    vertex.normal = normal;
    vertex.uv = nexum::core::Vec2{0.0F, 0.0F};
    vertex.positionBone = positionBone;
    vertex.normalBone = normalBone;
    return vertex;
}

// The pose of three bones of the knowledge center (docs/specs/formatos/modelos-bmd.md, "Pose de três ossos"),
// made from the Euler angles of its table by the conversion, as a file would give them: one action with one
// key, and the bones raiz, filho and neto.
[[nodiscard]] inline nexum::assets::Model ThreeBones() {
    using nexum::core::Vec3;
    formats::SourceModel source;
    formats::SourceAction action;
    action.keyCount = 1;
    source.actions = {action};
    const auto bone = [](const char* name, std::int16_t parent, Vec3 position, Vec3 angles) {
        formats::SourceBone made;
        made.name = name;
        made.parent = parent;
        made.positions = {position};
        made.rotations = {angles};
        return made;
    };
    source.bones = {bone("raiz", -1, Vec3{10.0F, 20.0F, 30.0F}, Vec3{0.3F, -0.4F, 0.5F}),
                    bone("filho", 0, Vec3{4.0F, -1.0F, 2.0F}, Vec3{-0.6F, 0.2F, 0.7F}),
                    bone("neto", 1, Vec3{0.5F, 3.0F, -2.0F}, Vec3{0.8F, 0.9F, -0.1F})};
    return convert::ConvertModel(source, nexum::core::Sha256Of({})).model;
}

// The synthetic model of the knowledge center, through the reading and the conversion.
[[nodiscard]] inline nexum::assets::Model Synthetic() {
    auto source = formats::ReadModelBody(SyntheticModelBody());
    REQUIRE(source.has_value());
    return convert::ConvertModel(*source, nexum::core::Sha256Of({})).model;
}

// A key of a bone: the position and the Euler angles, in radians. The quaternion is turned Rz × Ry × Rx in
// double and rounded to float, as the conversion does.
struct Key {
    nexum::core::Vec3 position;
    nexum::core::Vec3 angles;
};

[[nodiscard]] inline nexum::assets::ModelBone Bone(std::int16_t parent, bool empty) {
    nexum::assets::ModelBone bone;
    bone.parent = parent;
    bone.empty = empty;
    return bone;
}

// A clip with the keys of each bone that is not empty, in the order of the bones; every bone has as many
// keys.
[[nodiscard]] inline nexum::assets::ModelClip Clip(const std::vector<std::vector<Key>>& keysOfBones) {
    nexum::assets::ModelClip clip;
    if (!keysOfBones.empty()) {
        clip.keyCount = static_cast<std::uint16_t>(keysOfBones.front().size());
    }
    for (const std::vector<Key>& keys : keysOfBones) {
        for (const Key& key : keys) {
            clip.positions.push_back(key.position);
            clip.rotations.push_back(
                nexum::core::Quat{nexum::core::RotationFromEuler(nexum::core::DVec3{key.angles})});
            clip.eulerAngles.push_back(key.angles);
        }
    }
    return clip;
}

// The model of the engine accepts it, as the pose and the glTF ask.
[[nodiscard]] inline nexum::assets::Model Checked(nexum::assets::Model model) {
    const auto bytes = nexum::assets::WriteModel(model);
    INFO((bytes ? std::string{} : bytes.error().message));
    REQUIRE(bytes.has_value());
    return model;
}

[[nodiscard]] inline float Radians(double degrees) {
    return static_cast<float>(degrees * std::numbers::pi / 180.0);
}

// A texture of the engine of `width` × `height` pixels whose values start at `first` and grow by 1 for each
// channel, so two textures with different `first` have different pixels.
[[nodiscard]] inline nexum::assets::Texture TestTexture(std::uint32_t width, std::uint32_t height,
                                                        std::uint8_t first, bool hasAlpha, bool hasHoles) {
    nexum::assets::Texture texture;
    texture.image = nexum::core::Image(width, height);
    auto value = first;
    for (nexum::core::Rgba8& pixel : texture.image.Pixels()) {
        pixel =
            nexum::core::Rgba8{value, static_cast<std::uint8_t>(value + 1U),
                               static_cast<std::uint8_t>(value + 2U), static_cast<std::uint8_t>(value + 3U)};
        value = static_cast<std::uint8_t>(value + 4U);
    }
    texture.original = nexum::assets::TextureSize{width, height};
    texture.logical = texture.original;
    texture.hasAlpha = hasAlpha;
    texture.hasHoles = hasHoles;
    texture.conversionVersion = 1;
    texture.source = nexum::core::Sha256Of({});
    return texture;
}

} // namespace muimport::tests
