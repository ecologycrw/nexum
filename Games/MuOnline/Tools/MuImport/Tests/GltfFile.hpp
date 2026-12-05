#pragma once

// The glTF that the export writes, read by cgltf (CA-13 of slice 3): another code than the writer, which
// parses the .glb, loads its binary chunk and validates it. The helpers give the values of its accessors and
// place the bones and the vertices as a program that plays the glTF does: each node by its translation and
// rotation, under its parent, and each vertex by its joint, times its inverse bind matrix.
//
// cgltf only exists in these tests (ADR 0044): its code is compiled once, in GltfExportTest.cpp, where
// Tests/CMakeLists.txt defines CGLTF_IMPLEMENTATION.

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <cgltf.h>
#include <doctest/doctest.h>

#include "Nexum/Core/Math.hpp"

namespace muimport::tests {

// A .glb read and validated by cgltf. It keeps its own copy of the bytes, because cgltf points into them for
// the binary chunk instead of copying it.
class ReadGltf {
public:
    explicit ReadGltf(std::span<const std::byte> bytes) : m_bytes(bytes.begin(), bytes.end()) {
        const cgltf_options options{};
        cgltf_data* parsed = nullptr;
        const cgltf_result result = cgltf_parse(&options, m_bytes.data(), m_bytes.size(), &parsed);
        m_data.reset(parsed);
        REQUIRE(result == cgltf_result_success);
        REQUIRE(cgltf_load_buffers(&options, m_data.get(), nullptr) == cgltf_result_success);
        REQUIRE(cgltf_validate(m_data.get()) == cgltf_result_success);
    }

    [[nodiscard]] const cgltf_data& operator*() const { return *m_data; }
    [[nodiscard]] const cgltf_data* operator->() const { return m_data.get(); }

private:
    struct Free {
        void operator()(cgltf_data* data) const { cgltf_free(data); }
    };

    // Before the data, which points into it, so it is destroyed after the data.
    std::vector<std::byte> m_bytes;
    std::unique_ptr<cgltf_data, Free> m_data;
};

// A text of the glTF, with the escapes of JSON decoded, as cgltf keeps them.
[[nodiscard]] inline std::string Decoded(const char* text) {
    REQUIRE(text != nullptr);
    std::string decoded(text);
    decoded.push_back('\0');
    decoded.resize(cgltf_decode_string(decoded.data()));
    return decoded;
}

// Every component of every element of the accessor, as floats.
[[nodiscard]] inline std::vector<float> Floats(const cgltf_accessor* accessor) {
    REQUIRE(accessor != nullptr);
    std::vector<float> values(accessor->count * cgltf_num_components(accessor->type));
    REQUIRE(cgltf_accessor_unpack_floats(accessor, values.data(), values.size()) == values.size());
    return values;
}

// Every component of every element of the accessor, as whole numbers.
[[nodiscard]] inline std::vector<std::uint32_t> WholeNumbers(const cgltf_accessor* accessor) {
    REQUIRE(accessor != nullptr);
    const std::size_t width = cgltf_num_components(accessor->type);
    std::vector<std::uint32_t> values(accessor->count * width);
    for (std::size_t element = 0; element < accessor->count; ++element) {
        REQUIRE(cgltf_accessor_read_uint(accessor, element, &values[element * width], width));
    }
    return values;
}

[[nodiscard]] inline const cgltf_accessor* AttributeOf(const cgltf_primitive& primitive,
                                                       cgltf_attribute_type type) {
    for (std::size_t at = 0; at < primitive.attributes_count; ++at) {
        if (primitive.attributes[at].type == type && primitive.attributes[at].index == 0) {
            return primitive.attributes[at].data;
        }
    }
    FAIL("the primitive has no such attribute");
    return nullptr;
}

// The element of an accessor of 3 floats.
[[nodiscard]] inline nexum::core::DVec3 Vec3At(std::span<const float> values, std::size_t element) {
    return nexum::core::DVec3{double{values[element * 3]}, double{values[(element * 3) + 1]},
                              double{values[(element * 3) + 2]}};
}

// The matrix of 16 floats, column by column, from `first`.
[[nodiscard]] inline nexum::core::DMat4 MatrixAt(std::span<const float> values, std::size_t first) {
    nexum::core::DMat4 matrix{1.0};
    for (int column = 0; column < 4; ++column) {
        for (int row = 0; row < 4; ++row) {
            matrix[column][row] = double{values[first + static_cast<std::size_t>((column * 4) + row)]};
        }
    }
    return matrix;
}

// The quaternion x, y, z and w of 4 floats from `first`.
[[nodiscard]] inline nexum::core::DQuat QuatAt(std::span<const float> values, std::size_t first) {
    nexum::core::DQuat rotation;
    rotation.x = double{values[first]};
    rotation.y = double{values[first + 1]};
    rotation.z = double{values[first + 2]};
    rotation.w = double{values[first + 3]};
    return rotation;
}

// The translation and the rotation of each node: those of the node, or those of a key of an animation.
struct NodePlaces {
    std::vector<nexum::core::DVec3> translations;
    std::vector<nexum::core::DQuat> rotations;
};

// Where each node is by itself, without the animations.
[[nodiscard]] inline NodePlaces RestPlaces(const cgltf_data& data) {
    NodePlaces places;
    for (std::size_t at = 0; at < data.nodes_count; ++at) {
        const cgltf_node& node = data.nodes[at];
        REQUIRE_FALSE(node.has_matrix);
        REQUIRE_FALSE(node.has_scale);
        places.translations.push_back(node.has_translation ? Vec3At(node.translation, 0)
                                                           : nexum::core::DVec3{0.0, 0.0, 0.0});
        places.rotations.push_back(node.has_rotation ? QuatAt(node.rotation, 0) : nexum::core::DQuat{});
    }
    return places;
}

// Where each node is at the key `key` of the animation: the outputs of its channels at that key replace the
// places of the nodes they target.
[[nodiscard]] inline NodePlaces KeyPlaces(const cgltf_data& data, const cgltf_animation& animation,
                                          std::size_t key) {
    NodePlaces places = RestPlaces(data);
    for (std::size_t at = 0; at < animation.channels_count; ++at) {
        const cgltf_animation_channel& channel = animation.channels[at];
        const std::size_t node = cgltf_node_index(&data, channel.target_node);
        const std::vector<float> output = Floats(channel.sampler->output);
        if (channel.target_path == cgltf_animation_path_type_translation) {
            places.translations[node] = Vec3At(output, key);
        } else {
            REQUIRE(channel.target_path == cgltf_animation_path_type_rotation);
            places.rotations[node] = QuatAt(output, key * 4);
        }
    }
    return places;
}

// The matrix of the node in the scene: its parents first, as glTF places it.
[[nodiscard]] inline nexum::core::DMat4 WorldOf(const cgltf_data& data, const NodePlaces& places,
                                                const cgltf_node* node) {
    nexum::core::DMat4 world{1.0};
    for (; node != nullptr; node = node->parent) {
        const std::size_t at = cgltf_node_index(&data, node);
        world = nexum::core::MakeTransform(places.translations[at], places.rotations[at]) * world;
    }
    return world;
}

// Where the skin of the mesh node takes the vertex of the primitive with the nodes at `places`: the matrix of
// its joint, times the inverse bind matrix of the joint, times its position.
[[nodiscard]] inline nexum::core::DVec3 SkinnedPosition(const cgltf_data& data, const NodePlaces& places,
                                                        const cgltf_primitive& primitive,
                                                        std::size_t vertex) {
    REQUIRE(data.skins_count == 1);
    const cgltf_skin& skin = data.skins[0];
    const std::vector<std::uint32_t> joints =
        WholeNumbers(AttributeOf(primitive, cgltf_attribute_type_joints));
    const std::vector<float> weights = Floats(AttributeOf(primitive, cgltf_attribute_type_weights));
    CHECK(weights[vertex * 4] == 1.0F);
    const std::size_t joint = joints[vertex * 4];
    const nexum::core::DMat4 inverseBind = MatrixAt(Floats(skin.inverse_bind_matrices), joint * 16);
    const std::vector<float> positions = Floats(AttributeOf(primitive, cgltf_attribute_type_position));
    return nexum::core::TransformPoint(WorldOf(data, places, skin.joints[joint]) * inverseBind,
                                       Vec3At(positions, vertex));
}

} // namespace muimport::tests
