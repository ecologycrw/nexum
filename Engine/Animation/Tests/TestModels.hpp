#pragma once

// Models of the engine written by hand for the tests of the animations: the pieces of a model (a bone, a clip
// with the keys of its bones and a vertex) and the pose of three bones of the knowledge center. All of them
// content of the Nexum's own.

#include <cstdint>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "Nexum/Assets/Model.hpp"
#include "Nexum/Core/Math.hpp"

namespace nexum::animation::tests {

[[nodiscard]] inline assets::ModelVertex Vertex(core::Vec3 position, std::uint16_t positionBone,
                                                core::Vec3 normal, std::uint16_t normalBone) {
    assets::ModelVertex vertex;
    vertex.position = position;
    vertex.normal = normal;
    vertex.uv = core::Vec2{0.0F, 0.0F};
    vertex.positionBone = positionBone;
    vertex.normalBone = normalBone;
    return vertex;
}

// A key of a bone: the position and the Euler angles, in radians. The quaternion is turned Rz × Ry × Rx in
// double and rounded to float, as the importer writes it.
struct Key {
    core::Vec3 position;
    core::Vec3 angles;
};

[[nodiscard]] inline assets::ModelBone Bone(std::int16_t parent, bool empty) {
    assets::ModelBone bone;
    bone.parent = parent;
    bone.empty = empty;
    return bone;
}

// A clip with the keys of each bone that is not empty, in the order of the bones; every bone has as many
// keys.
[[nodiscard]] inline assets::ModelClip Clip(const std::vector<std::vector<Key>>& keysOfBones) {
    assets::ModelClip clip;
    if (!keysOfBones.empty()) {
        clip.keyCount = static_cast<std::uint16_t>(keysOfBones.front().size());
    }
    for (const std::vector<Key>& keys : keysOfBones) {
        for (const Key& key : keys) {
            clip.positions.push_back(key.position);
            clip.rotations.push_back(core::Quat{core::RotationFromEuler(core::DVec3{key.angles})});
            clip.eulerAngles.push_back(key.angles);
        }
    }
    return clip;
}

// The model of the engine accepts it, as the pose asks.
[[nodiscard]] inline assets::Model Checked(assets::Model model) {
    const auto bytes = assets::WriteModel(model);
    INFO((bytes ? std::string{} : bytes.error().message));
    REQUIRE(bytes.has_value());
    return model;
}

[[nodiscard]] inline float Radians(double degrees) {
    return static_cast<float>(degrees * std::numbers::pi / 180.0);
}

// The pose of three bones of the knowledge center (the spec of the models of the original, "Pose de três
// ossos"): one clip with one key, and the bones raiz, filho and neto, each the child of the one before.
[[nodiscard]] inline assets::Model ThreeBones() {
    using core::Vec3;
    assets::Model model;
    model.bones = {Bone(-1, false), Bone(0, false), Bone(1, false)};
    model.bones[0].name = "raiz";
    model.bones[1].name = "filho";
    model.bones[2].name = "neto";
    model.clips = {Clip({{Key{Vec3{10.0F, 20.0F, 30.0F}, Vec3{0.3F, -0.4F, 0.5F}}},
                         {Key{Vec3{4.0F, -1.0F, 2.0F}, Vec3{-0.6F, 0.2F, 0.7F}}},
                         {Key{Vec3{0.5F, 3.0F, -2.0F}, Vec3{0.8F, 0.9F, -0.1F}}}})};
    return Checked(std::move(model));
}

} // namespace nexum::animation::tests
