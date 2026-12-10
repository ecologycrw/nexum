#include "MuImport/Output/GltfExport.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "JsonWriter.hpp"
#include "MuImport/Output/ApproximateNormals.hpp"
#include "Nexum/Animation/KeyPose.hpp"
#include "Nexum/Animation/Skeleton.hpp"
#include "Nexum/Core/Assert.hpp"
#include "Nexum/Core/ByteWriter.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Platform/Png.hpp"

namespace muimport::output {

namespace {

namespace animation = nexum::animation;
namespace assets = nexum::assets;
namespace core = nexum::core;

// The numbers of glTF 2.0, from its specification (the Khronos Group): the binary file ("GLB File Format
// Specification") and the codes of its properties ("Properties Reference").
// "glTF", "JSON" and "BIN" with a zero, read as numbers in little-endian.
constexpr std::uint32_t kGlbMagic = 0x46546C67;
constexpr std::uint32_t kGlbVersion = 2;
constexpr std::uint32_t kJsonChunkType = 0x4E4F534A;
constexpr std::uint32_t kBinChunkType = 0x004E4942;
constexpr std::uint64_t kGlbHeaderSize = 12;
constexpr std::uint64_t kChunkHeaderSize = 8;
// The chunks, and the views inside the binary chunk, start at multiples of 4 bytes.
constexpr std::size_t kAlignment = 4;
constexpr std::uint32_t kFloatComponents = 5126;
constexpr std::uint32_t kUnsignedShortComponents = 5123;
constexpr std::uint32_t kUnsignedIntComponents = 5125;
constexpr std::uint32_t kArrayBufferTarget = 34962;
constexpr std::uint32_t kElementArrayBufferTarget = 34963;
constexpr std::uint32_t kNearestFilter = 9728;
constexpr std::uint32_t kRepeatWrap = 10497;

// The axes.

// (x, y, z) of the engine, Z up, becomes (x, z, -y) of glTF, Y up.
[[nodiscard]] core::DVec3 ToGltf(const core::DVec3& vector) {
    return core::DVec3{vector.x, vector.z, -vector.y};
}

[[nodiscard]] core::Vec3 ToGltf(const core::Vec3& vector) {
    return core::Vec3{vector.x, vector.z, -vector.y};
}

// The quaternion (x, y, z, w) becomes (x, z, -y, w): the axis of the turn changes as a vector does.
[[nodiscard]] core::Quat ToGltf(const core::Quat& rotation) {
    core::Quat turned = rotation;
    turned.y = rotation.z;
    turned.z = -rotation.y;
    return turned;
}

// The matrix of the same change of axes, and the one that undoes it. Its elements are matrix[column][row].
[[nodiscard]] core::DMat4 AxesToGltf() {
    core::DMat4 axes{1.0};
    axes[1][1] = 0.0;
    axes[1][2] = -1.0;
    axes[2][1] = 1.0;
    axes[2][2] = 0.0;
    return axes;
}

[[nodiscard]] core::DMat4 AxesFromGltf() {
    core::DMat4 axes{1.0};
    axes[1][1] = 0.0;
    axes[1][2] = 1.0;
    axes[2][1] = -1.0;
    axes[2][2] = 0.0;
    return axes;
}

[[nodiscard]] double Dot(const core::Quat& left, const core::Quat& right) {
    return (double{left.x} * double{right.x}) + (double{left.y} * double{right.y}) +
           (double{left.z} * double{right.z}) + (double{left.w} * double{right.w});
}

// A number of the pose, calculated in double, as a float of glTF, which asks for finite numbers. The keys of
// the bones are finite floats, but their sum along the tree can pass the largest float: then there is none.
[[nodiscard]] std::optional<float> FloatOf(double value) {
    if (std::isnan(value) || std::abs(value) > double{std::numeric_limits<float>::max()}) {
        return std::nullopt;
    }
    return static_cast<float>(value);
}

// The pieces of the glTF, before the text.

struct BufferView {
    std::size_t offset = 0;
    std::size_t length = 0;
    std::optional<std::uint32_t> target;
};

struct Accessor {
    std::size_t view = 0;
    std::uint32_t components = kFloatComponents;
    std::size_t count = 0;
    std::string_view type;
    // Only where glTF asks for them: the positions and the times of the keys.
    std::vector<float> min;
    std::vector<float> max;
};

struct Node {
    std::string name;
    std::vector<std::size_t> children;
    std::optional<core::Vec3> translation;
    std::optional<core::Quat> rotation;
    bool holdsMesh = false;
};

struct Primitive {
    std::size_t position = 0;
    std::size_t normal = 0;
    std::size_t uv = 0;
    std::size_t joints = 0;
    std::size_t weights = 0;
    std::size_t indices = 0;
    std::size_t material = 0;
};

struct Material {
    std::string name;
    std::optional<std::size_t> texture;
    bool doubleSided = false;
    bool cutout = false;
};

struct Channel {
    std::size_t node = 0;
    std::string_view path;
    std::size_t output = 0;
};

struct Animation {
    std::string name;
    std::size_t input = 0;
    std::vector<Channel> channels;
};

struct Gltf {
    std::string name;
    std::vector<Node> nodes;
    std::size_t rootNode = 0;
    std::vector<Primitive> primitives;
    std::size_t inverseBindMatrices = 0;
    std::size_t joints = 0;
    std::vector<Material> materials;
    // The view of each image; texture i shows image i.
    std::vector<std::size_t> images;
    std::vector<Animation> animations;
    std::vector<BufferView> views;
    std::vector<Accessor> accessors;
    core::ByteWriter binary;
};

// The binary data.

[[nodiscard]] std::size_t AddView(Gltf& gltf, std::span<const std::byte> bytes,
                                  std::optional<std::uint32_t> target) {
    while (gltf.binary.Size() % kAlignment != 0) {
        gltf.binary.Write(std::uint8_t{0});
    }
    gltf.views.push_back(BufferView{.offset = gltf.binary.Size(), .length = bytes.size(), .target = target});
    gltf.binary.WriteBytes(bytes);
    return gltf.views.size() - 1;
}

[[nodiscard]] std::size_t AddAccessor(Gltf& gltf, Accessor accessor) {
    gltf.accessors.push_back(std::move(accessor));
    return gltf.accessors.size() - 1;
}

// Floats, `width` for each element of the type, with the bounds of each component when `bounded`.
[[nodiscard]] std::size_t AddFloats(Gltf& gltf, std::span<const float> values, std::string_view type,
                                    std::size_t width, std::optional<std::uint32_t> target, bool bounded) {
    NEXUM_ASSERT(!values.empty() && values.size() % width == 0);
    core::ByteWriter writer;
    for (const float value : values) {
        writer.WriteFloat(value);
    }
    Accessor accessor{.view = AddView(gltf, writer.Bytes(), target),
                      .components = kFloatComponents,
                      .count = values.size() / width,
                      .type = type,
                      .min = {},
                      .max = {}};
    if (bounded) {
        accessor.min.assign(values.begin(), values.begin() + static_cast<std::ptrdiff_t>(width));
        accessor.max = accessor.min;
        for (std::size_t at = width; at < values.size(); ++at) {
            const std::size_t component = at % width;
            accessor.min[component] = std::min(accessor.min[component], values[at]);
            accessor.max[component] = std::max(accessor.max[component], values[at]);
        }
    }
    return AddAccessor(gltf, std::move(accessor));
}

// Whole numbers of 16 or 32 bits.
template <typename Value>
[[nodiscard]] std::size_t AddWholeNumbers(Gltf& gltf, std::span<const Value> values, std::string_view type,
                                          std::size_t width, std::uint32_t components, std::uint32_t target) {
    NEXUM_ASSERT(!values.empty() && values.size() % width == 0);
    core::ByteWriter writer;
    for (const Value value : values) {
        writer.Write(value);
    }
    return AddAccessor(gltf, Accessor{.view = AddView(gltf, writer.Bytes(), target),
                                      .components = components,
                                      .count = values.size() / width,
                                      .type = type,
                                      .min = {},
                                      .max = {}});
}

// The skeleton.

[[nodiscard]] std::vector<Node> BoneNodes(const assets::Model& model,
                                          std::optional<animation::ClipKey> reference) {
    std::vector<Node> nodes(model.bones.size());
    std::size_t animated = 0;
    for (std::size_t bone = 0; bone < model.bones.size(); ++bone) {
        const assets::ModelBone& source = model.bones[bone];
        Node& node = nodes[bone];
        node.name = source.name;
        if (source.parent >= 0) {
            nodes[static_cast<std::size_t>(source.parent)].children.push_back(bone);
        }
        if (source.empty) {
            continue;
        }
        if (reference) {
            // The key of the reference, so the nodes are already in the pose of the vertices.
            const assets::ModelClip& clip = model.clips[reference->clip];
            const std::size_t at = (animated * std::size_t{clip.keyCount}) + reference->key;
            node.translation = ToGltf(clip.positions[at]);
            node.rotation = ToGltf(clip.rotations[at]);
        }
        ++animated;
    }
    return nodes;
}

// The inverse of each bone in the reference pose, in the axes of glTF, column by column. The bone is a turn
// and a move, so the last row of its inverse is exactly (0, 0, 0, 1), as glTF asks.
[[nodiscard]] core::Result<std::vector<float>> InverseBindMatrices(std::span<const core::DMat4> pose) {
    const core::DMat4 toGltf = AxesToGltf();
    const core::DMat4 fromGltf = AxesFromGltf();
    std::vector<float> values;
    values.reserve(pose.size() * 16);
    for (std::size_t bone = 0; bone < pose.size(); ++bone) {
        core::DMat4 inverse = toGltf * core::Inverse(pose[bone]) * fromGltf;
        inverse[0][3] = 0.0;
        inverse[1][3] = 0.0;
        inverse[2][3] = 0.0;
        inverse[3][3] = 1.0;
        for (int column = 0; column < 4; ++column) {
            for (int row = 0; row < 4; ++row) {
                const std::optional<float> value = FloatOf(inverse[column][row]);
                if (!value) {
                    return core::MakeError("in the reference pose, the inverse of bone " +
                                           std::to_string(bone) + " does not fit a float of glTF");
                }
                values.push_back(*value);
            }
        }
    }
    return values;
}

// The meshes.

// `meshIndex` is the position of the mesh in the model, for the reason of a refusal.
[[nodiscard]] core::Result<Primitive> AddPrimitive(Gltf& gltf, const assets::ModelMesh& mesh,
                                                   std::size_t meshIndex, std::span<const core::DMat4> pose,
                                                   std::size_t material, std::size_t& zeroNormals) {
    std::vector<float> positions;
    std::vector<float> normals;
    std::vector<float> uvs;
    std::vector<std::uint16_t> joints;
    std::vector<float> weights;
    positions.reserve(mesh.vertices.size() * 3);
    normals.reserve(mesh.vertices.size() * 3);
    uvs.reserve(mesh.vertices.size() * 2);
    joints.reserve(mesh.vertices.size() * 4);
    weights.reserve(mesh.vertices.size() * 4);
    for (std::size_t at = 0; at < mesh.vertices.size(); ++at) {
        const assets::ModelVertex& vertex = mesh.vertices[at];
        const core::DVec3 position = ToGltf(animation::PlacedPosition(pose, vertex));
        const std::optional<float> x = FloatOf(position.x);
        const std::optional<float> y = FloatOf(position.y);
        const std::optional<float> z = FloatOf(position.z);
        if (!x || !y || !z) {
            return core::MakeError("in the reference pose, the position of vertex " + std::to_string(at) +
                                   " of mesh " + std::to_string(meshIndex) + " does not fit a float of glTF");
        }
        positions.insert(positions.end(), {*x, *y, *z});
        // The turn of the pose keeps the length of the normal, a finite float, and the normal is normalized.
        core::DVec3 normal = ToGltf(animation::PlacedNormal(pose, vertex));
        const double length = core::Length(normal);
        if (length > 0.0) {
            normal /= length;
        } else {
            normal = core::DVec3{0.0, 1.0, 0.0};
            ++zeroNormals;
        }
        normals.insert(normals.end(), {static_cast<float>(normal.x), static_cast<float>(normal.y),
                                       static_cast<float>(normal.z)});
        // U and V as the file gives them: V = 0 is the top row of the image in the engine and in glTF.
        uvs.insert(uvs.end(), {vertex.uv.x, vertex.uv.y});
        joints.insert(joints.end(),
                      {vertex.positionBone, std::uint16_t{0}, std::uint16_t{0}, std::uint16_t{0}});
        weights.insert(weights.end(), {1.0F, 0.0F, 0.0F, 0.0F});
    }
    Primitive primitive;
    primitive.position = AddFloats(gltf, positions, "VEC3", 3, kArrayBufferTarget, true);
    primitive.normal = AddFloats(gltf, normals, "VEC3", 3, kArrayBufferTarget, false);
    primitive.uv = AddFloats(gltf, uvs, "VEC2", 2, kArrayBufferTarget, false);
    primitive.joints =
        AddWholeNumbers<std::uint16_t>(gltf, joints, "VEC4", 4, kUnsignedShortComponents, kArrayBufferTarget);
    primitive.weights = AddFloats(gltf, weights, "VEC4", 4, kArrayBufferTarget, false);
    // The corners in the order of the file: the front turns counterclockwise in both axes.
    primitive.indices = AddWholeNumbers<std::uint32_t>(gltf, mesh.indices, "SCALAR", 1,
                                                       kUnsignedIntComponents, kElementArrayBufferTarget);
    primitive.material = material;
    return primitive;
}

// The materials and their images.

[[nodiscard]] core::Result<void> AddMaterials(Gltf& gltf, const assets::Model& model,
                                              const GltfOptions& options,
                                              std::vector<std::optional<std::size_t>>& materialOf) {
    // For each texture of the options, its texture in the glTF.
    std::vector<std::optional<std::size_t>> textureOf(options.textures.size());
    for (const std::size_t source : MaterialsInGltf(model, options.leftOut)) {
        Material material;
        material.name = model.materials[source].texture;
        if (const std::optional<std::size_t> texture = options.textureOfMaterial[source]) {
            NEXUM_ASSERT(*texture < options.textures.size());
            const assets::Texture& image = options.textures[*texture];
            if (!textureOf[*texture]) {
                const auto png = nexum::platform::EncodePng(image.image);
                if (!png) {
                    return core::MakeError("the texture of the material " + std::to_string(source) + ", " +
                                           material.name + ", cannot become a PNG: " + png.error().message);
                }
                gltf.images.push_back(AddView(gltf, *png, std::nullopt));
                textureOf[*texture] = gltf.images.size() - 1;
            }
            material.texture = textureOf[*texture];
            material.doubleSided = image.hasAlpha;
            material.cutout = image.hasAlpha;
        }
        materialOf[source] = gltf.materials.size();
        gltf.materials.push_back(std::move(material));
    }
    return {};
}

// The animations.

[[nodiscard]] std::vector<float> KeyTimes(std::size_t keyCount) {
    std::vector<float> times;
    times.reserve(keyCount);
    for (std::size_t key = 0; key < keyCount; ++key) {
        times.push_back(static_cast<float>(static_cast<double>(key) * kGltfSecondsPerKey));
    }
    return times;
}

void AddChannels(Gltf& gltf, const assets::ModelClip& clip, std::size_t bone, std::size_t animated,
                 Animation& animation) {
    const std::size_t first = animated * std::size_t{clip.keyCount};
    std::vector<float> translations;
    std::vector<float> rotations;
    translations.reserve(std::size_t{clip.keyCount} * 3);
    rotations.reserve(std::size_t{clip.keyCount} * 4);
    std::optional<core::Quat> previous;
    for (std::size_t key = 0; key < clip.keyCount; ++key) {
        const core::Vec3 position = ToGltf(clip.positions[first + key]);
        translations.insert(translations.end(), {position.x, position.y, position.z});
        core::Quat rotation = ToGltf(clip.rotations[first + key]);
        if (previous && Dot(*previous, rotation) < 0.0) {
            // The same turn, the short way from the previous key.
            rotation.x = -rotation.x;
            rotation.y = -rotation.y;
            rotation.z = -rotation.z;
            rotation.w = -rotation.w;
        }
        rotations.insert(rotations.end(), {rotation.x, rotation.y, rotation.z, rotation.w});
        previous = rotation;
    }
    animation.channels.push_back(
        Channel{.node = bone,
                .path = "translation",
                .output = AddFloats(gltf, translations, "VEC3", 3, std::nullopt, false)});
    animation.channels.push_back(
        Channel{.node = bone,
                .path = "rotation",
                .output = AddFloats(gltf, rotations, "VEC4", 4, std::nullopt, false)});
}

void AddAnimations(Gltf& gltf, const assets::Model& model) {
    if (assets::AnimatedBoneCount(model) == 0) {
        return;
    }
    for (std::size_t clipIndex = 0; clipIndex < model.clips.size(); ++clipIndex) {
        const assets::ModelClip& clip = model.clips[clipIndex];
        if (clip.keyCount == 0) {
            continue;
        }
        Animation animation;
        animation.name = "clip " + std::to_string(clipIndex);
        animation.input = AddFloats(gltf, KeyTimes(clip.keyCount), "SCALAR", 1, std::nullopt, true);
        std::size_t animated = 0;
        for (std::size_t bone = 0; bone < model.bones.size(); ++bone) {
            if (!model.bones[bone].empty) {
                AddChannels(gltf, clip, bone, animated, animation);
                ++animated;
            }
        }
        gltf.animations.push_back(std::move(animation));
    }
}

// The text of the glTF.

void WriteIndices(JsonWriter& json, std::string_view key, std::span<const std::size_t> indices) {
    json.Key(key);
    json.BeginArray();
    for (const std::size_t index : indices) {
        json.Unsigned(index);
    }
    json.EndArray();
}

void WriteFloats(JsonWriter& json, std::string_view key, std::span<const float> values) {
    json.Key(key);
    json.BeginArray();
    for (const float value : values) {
        json.Float(value);
    }
    json.EndArray();
}

void WriteNodes(JsonWriter& json, const Gltf& gltf) {
    json.Key("nodes");
    json.BeginArray();
    for (const Node& node : gltf.nodes) {
        json.BeginObject();
        json.Key("name");
        json.String(node.name);
        if (!node.children.empty()) {
            WriteIndices(json, "children", node.children);
        }
        if (node.translation) {
            const core::Vec3& move = *node.translation;
            WriteFloats(json, "translation", std::vector<float>{move.x, move.y, move.z});
        }
        if (node.rotation) {
            const core::Quat& turn = *node.rotation;
            WriteFloats(json, "rotation", std::vector<float>{turn.x, turn.y, turn.z, turn.w});
        }
        if (node.holdsMesh) {
            json.Key("mesh");
            json.Unsigned(0);
            json.Key("skin");
            json.Unsigned(0);
        }
        json.EndObject();
    }
    json.EndArray();
}

void WriteMeshAndSkin(JsonWriter& json, const Gltf& gltf) {
    json.Key("meshes");
    json.BeginArray();
    json.BeginObject();
    json.Key("name");
    json.String(gltf.name);
    json.Key("primitives");
    json.BeginArray();
    for (const Primitive& primitive : gltf.primitives) {
        json.BeginObject();
        json.Key("attributes");
        json.BeginObject();
        json.Key("POSITION");
        json.Unsigned(primitive.position);
        json.Key("NORMAL");
        json.Unsigned(primitive.normal);
        json.Key("TEXCOORD_0");
        json.Unsigned(primitive.uv);
        json.Key("JOINTS_0");
        json.Unsigned(primitive.joints);
        json.Key("WEIGHTS_0");
        json.Unsigned(primitive.weights);
        json.EndObject();
        json.Key("indices");
        json.Unsigned(primitive.indices);
        json.Key("material");
        json.Unsigned(primitive.material);
        json.EndObject();
    }
    json.EndArray();
    json.EndObject();
    json.EndArray();

    json.Key("skins");
    json.BeginArray();
    json.BeginObject();
    json.Key("inverseBindMatrices");
    json.Unsigned(gltf.inverseBindMatrices);
    json.Key("joints");
    json.BeginArray();
    for (std::size_t joint = 0; joint < gltf.joints; ++joint) {
        json.Unsigned(joint);
    }
    json.EndArray();
    json.Key("skeleton");
    json.Unsigned(gltf.rootNode);
    json.EndObject();
    json.EndArray();
}

void WriteMaterials(JsonWriter& json, const Gltf& gltf) {
    json.Key("materials");
    json.BeginArray();
    for (const Material& material : gltf.materials) {
        json.BeginObject();
        json.Key("name");
        json.String(material.name);
        json.Key("pbrMetallicRoughness");
        json.BeginObject();
        if (material.texture) {
            json.Key("baseColorTexture");
            json.BeginObject();
            json.Key("index");
            json.Unsigned(*material.texture);
            json.EndObject();
        }
        // A surface that is not metal and does not shine, closer to the drawing of the game than the metal
        // that glTF takes by default.
        json.Key("metallicFactor");
        json.Float(0.0F);
        json.Key("roughnessFactor");
        json.Float(1.0F);
        json.EndObject();
        if (material.cutout) {
            json.Key("alphaMode");
            json.String("MASK");
            json.Key("alphaCutoff");
            json.Float(kGltfCutoutAlpha);
        }
        if (material.doubleSided) {
            json.Key("doubleSided");
            json.Bool(true);
        }
        json.EndObject();
    }
    json.EndArray();
}

void WriteImages(JsonWriter& json, const Gltf& gltf) {
    json.Key("textures");
    json.BeginArray();
    for (std::size_t image = 0; image < gltf.images.size(); ++image) {
        json.BeginObject();
        json.Key("sampler");
        json.Unsigned(0);
        json.Key("source");
        json.Unsigned(image);
        json.EndObject();
    }
    json.EndArray();

    json.Key("images");
    json.BeginArray();
    for (const std::size_t view : gltf.images) {
        json.BeginObject();
        json.Key("bufferView");
        json.Unsigned(view);
        json.Key("mimeType");
        json.String("image/png");
        json.EndObject();
    }
    json.EndArray();

    json.Key("samplers");
    json.BeginArray();
    json.BeginObject();
    json.Key("magFilter");
    json.Unsigned(kNearestFilter);
    json.Key("minFilter");
    json.Unsigned(kNearestFilter);
    json.Key("wrapS");
    json.Unsigned(kRepeatWrap);
    json.Key("wrapT");
    json.Unsigned(kRepeatWrap);
    json.EndObject();
    json.EndArray();
}

void WriteAnimations(JsonWriter& json, const Gltf& gltf) {
    json.Key("animations");
    json.BeginArray();
    for (const Animation& animation : gltf.animations) {
        json.BeginObject();
        json.Key("name");
        json.String(animation.name);
        json.Key("channels");
        json.BeginArray();
        for (std::size_t channel = 0; channel < animation.channels.size(); ++channel) {
            json.BeginObject();
            json.Key("sampler");
            json.Unsigned(channel);
            json.Key("target");
            json.BeginObject();
            json.Key("node");
            json.Unsigned(animation.channels[channel].node);
            json.Key("path");
            json.String(animation.channels[channel].path);
            json.EndObject();
            json.EndObject();
        }
        json.EndArray();
        json.Key("samplers");
        json.BeginArray();
        for (const Channel& channel : animation.channels) {
            json.BeginObject();
            json.Key("input");
            json.Unsigned(animation.input);
            json.Key("output");
            json.Unsigned(channel.output);
            json.Key("interpolation");
            json.String("LINEAR");
            json.EndObject();
        }
        json.EndArray();
        json.EndObject();
    }
    json.EndArray();
}

void WriteData(JsonWriter& json, const Gltf& gltf) {
    json.Key("accessors");
    json.BeginArray();
    for (const Accessor& accessor : gltf.accessors) {
        json.BeginObject();
        json.Key("bufferView");
        json.Unsigned(accessor.view);
        json.Key("componentType");
        json.Unsigned(accessor.components);
        json.Key("count");
        json.Unsigned(accessor.count);
        json.Key("type");
        json.String(accessor.type);
        if (!accessor.min.empty()) {
            WriteFloats(json, "min", accessor.min);
            WriteFloats(json, "max", accessor.max);
        }
        json.EndObject();
    }
    json.EndArray();

    json.Key("bufferViews");
    json.BeginArray();
    for (const BufferView& view : gltf.views) {
        json.BeginObject();
        json.Key("buffer");
        json.Unsigned(0);
        json.Key("byteOffset");
        json.Unsigned(view.offset);
        json.Key("byteLength");
        json.Unsigned(view.length);
        if (view.target) {
            json.Key("target");
            json.Unsigned(*view.target);
        }
        json.EndObject();
    }
    json.EndArray();

    json.Key("buffers");
    json.BeginArray();
    json.BeginObject();
    json.Key("byteLength");
    json.Unsigned(gltf.binary.Size());
    json.EndObject();
    json.EndArray();
}

[[nodiscard]] std::string TextOf(const Gltf& gltf) {
    JsonWriter json;
    json.BeginObject();
    json.Key("asset");
    json.BeginObject();
    json.Key("version");
    json.String("2.0");
    json.Key("generator");
    json.String("Nexum muimport");
    json.EndObject();

    json.Key("scene");
    json.Unsigned(0);
    json.Key("scenes");
    json.BeginArray();
    json.BeginObject();
    json.Key("name");
    json.String(gltf.name);
    std::vector<std::size_t> roots{gltf.rootNode};
    if (!gltf.primitives.empty()) {
        roots.push_back(gltf.nodes.size() - 1);
    }
    WriteIndices(json, "nodes", roots);
    json.EndObject();
    json.EndArray();

    WriteNodes(json, gltf);
    if (!gltf.primitives.empty()) {
        WriteMeshAndSkin(json, gltf);
    }
    if (!gltf.materials.empty()) {
        WriteMaterials(json, gltf);
    }
    if (!gltf.images.empty()) {
        WriteImages(json, gltf);
    }
    if (!gltf.animations.empty()) {
        WriteAnimations(json, gltf);
    }
    if (gltf.binary.Size() > 0) {
        WriteData(json, gltf);
    }
    json.EndObject();
    return json.TakeText();
}

// The .glb: the header, the chunk of the text, padded with spaces, and the chunk of the binary data, padded
// with zeros, when there is any.
[[nodiscard]] core::Result<std::vector<std::byte>> GlbOf(std::string text, core::ByteWriter& binary) {
    while (text.size() % kAlignment != 0) {
        text.push_back(' ');
    }
    while (binary.Size() % kAlignment != 0) {
        binary.Write(std::uint8_t{0});
    }
    std::uint64_t size = kGlbHeaderSize + kChunkHeaderSize + text.size();
    if (binary.Size() > 0) {
        size += kChunkHeaderSize + binary.Size();
    }
    if (size > std::numeric_limits<std::uint32_t>::max()) {
        return core::MakeError("the glTF would have " + std::to_string(size) +
                               " bytes, more than the 4 GiB of a .glb");
    }
    core::ByteWriter glb;
    glb.Write(kGlbMagic);
    glb.Write(kGlbVersion);
    glb.Write(static_cast<std::uint32_t>(size));
    glb.Write(static_cast<std::uint32_t>(text.size()));
    glb.Write(kJsonChunkType);
    glb.WriteBytes(std::as_bytes(std::span(text.data(), text.size())));
    if (binary.Size() > 0) {
        glb.Write(static_cast<std::uint32_t>(binary.Size()));
        glb.Write(kBinChunkType);
        glb.WriteBytes(binary.Bytes());
    }
    return glb.TakeBytes();
}

} // namespace

std::vector<std::size_t> MeshesInGltf(const assets::Model& model, const std::vector<bool>& leftOut) {
    NEXUM_ASSERT(leftOut.size() == model.meshes.size());
    std::vector<std::size_t> meshes;
    for (std::size_t mesh = 0; mesh < model.meshes.size(); ++mesh) {
        if (!leftOut[mesh] && !model.meshes[mesh].indices.empty()) {
            meshes.push_back(mesh);
        }
    }
    return meshes;
}

std::vector<std::size_t> MaterialsInGltf(const assets::Model& model, const std::vector<bool>& leftOut) {
    std::vector<std::size_t> materials;
    for (const std::size_t mesh : MeshesInGltf(model, leftOut)) {
        materials.push_back(model.meshes[mesh].material);
    }
    std::ranges::sort(materials);
    const auto repeated = std::ranges::unique(materials);
    materials.erase(repeated.begin(), repeated.end());
    return materials;
}

core::Result<GltfFile> ExportGltf(const assets::Model& model, const GltfOptions& options) {
    NEXUM_ASSERT(options.leftOut.size() == model.meshes.size());
    NEXUM_ASSERT(options.textureOfMaterial.size() == model.materials.size());

    std::vector<core::DMat4> pose(model.bones.size());
    animation::ReferencePose(animation::Skeleton(model.bones), model.clips, pose);
    Gltf gltf;
    gltf.name = options.name;
    gltf.nodes = BoneNodes(model, animation::ReferenceKey(model.clips));
    gltf.joints = model.bones.size();

    // The root of the bones, after them.
    Node root;
    root.name = options.name;
    for (std::size_t bone = 0; bone < model.bones.size(); ++bone) {
        if (model.bones[bone].parent < 0) {
            root.children.push_back(bone);
        }
    }
    gltf.rootNode = gltf.nodes.size();
    gltf.nodes.push_back(std::move(root));

    GltfFile file;
    std::vector<std::optional<std::size_t>> materialOf(model.materials.size());
    if (auto added = AddMaterials(gltf, model, options, materialOf); !added) {
        return tl::unexpected(added.error());
    }
    const std::vector<std::size_t> meshes = MeshesInGltf(model, options.leftOut);
    const std::vector<std::size_t> approximate = CountApproximateNormals(model);
    for (const std::size_t mesh : meshes) {
        const assets::ModelMesh& source = model.meshes[mesh];
        const std::optional<std::size_t> material = materialOf[source.material];
        NEXUM_ASSERT(material.has_value());
        auto primitive = AddPrimitive(gltf, source, mesh, pose, *material, file.zeroNormals);
        if (!primitive) {
            return tl::unexpected(primitive.error());
        }
        gltf.primitives.push_back(*primitive);
        file.approximateNormals += approximate[mesh];
    }
    if (!gltf.primitives.empty()) {
        // The node of the mesh, after the root; the skin moves its vertices, so it has no place of its own.
        Node holder;
        holder.name = options.name;
        holder.holdsMesh = true;
        gltf.nodes.push_back(std::move(holder));
        const auto inverses = InverseBindMatrices(pose);
        if (!inverses) {
            return tl::unexpected(inverses.error());
        }
        gltf.inverseBindMatrices = AddFloats(gltf, *inverses, "MAT4", 16, std::nullopt, false);
    }
    AddAnimations(gltf, model);

    file.meshes = gltf.primitives.size();
    file.animations = gltf.animations.size();
    file.images = gltf.images.size();
    auto bytes = GlbOf(TextOf(gltf), gltf.binary);
    if (!bytes) {
        return tl::unexpected(bytes.error());
    }
    file.bytes = std::move(*bytes);
    return file;
}

} // namespace muimport::output
