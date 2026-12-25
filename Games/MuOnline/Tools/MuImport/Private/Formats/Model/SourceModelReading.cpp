#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "MuImport/Formats/Model/SourceModel.hpp"
#include "MuImport/Text/MessageText.hpp"
#include "Nexum/Core/ByteReader.hpp"
#include "SourceModelChecks.hpp"

namespace muimport::formats {

namespace {

using nexum::core::ByteReader;
using nexum::core::MakeError;
using nexum::core::Result;
using nexum::core::Vec2;
using nexum::core::Vec3;

// The sizes of the parts of the body, in bytes (docs/specs/formatos/modelos-bmd.md, "Estrutura", of the
// knowledge center).
constexpr std::size_t kTextSize = 32;
constexpr std::size_t kVec3Size = 12;
constexpr std::size_t kMeshHeaderSize = 10;
constexpr std::size_t kVertexSize = 16;
constexpr std::size_t kNormalSize = 20;
constexpr std::size_t kUvSize = 8;
constexpr std::size_t kTriangleSize = 64;
constexpr std::size_t kActionHeaderSize = 3;
// The padding after the bone of a vertex and of a normal.
constexpr std::size_t kBonePadding = 2;
// What a normal has after its vector: an index the game does not use and 2 bytes of padding.
constexpr std::size_t kNormalTail = 4;
// The padding after the corner count of a triangle.
constexpr std::size_t kCornerPadding = 1;
// A triangle gives 4 indices of each kind, of which only the first 3 count.
constexpr std::size_t kIndicesPerKind = 4;
// What a triangle has after its indices, which the game does not use as data of the model: padding and the
// coordinates of a light map, which may hold leftovers of memory.
constexpr std::size_t kTriangleTail = 38;
constexpr std::int8_t kTriangleCorners = 3;

static_assert(kVertexSize == 2 + kBonePadding + kVec3Size);
static_assert(kNormalSize == 2 + kBonePadding + kVec3Size + kNormalTail);
static_assert(kTriangleSize == 1 + kCornerPadding + (3 * kIndicesPerKind * 2) + kTriangleTail);

// The smallest mesh, without vertices: its header and the name of its texture.
constexpr std::size_t kSmallestMesh = kMeshHeaderSize + kTextSize;
// The smallest bone, an empty one: its first byte.
constexpr std::size_t kSmallestBone = 1;
// A key of a bone: its position and its rotation.
constexpr std::size_t kKeySize = 2 * kVec3Size;
// For the counts that the original game does not limit: the largest value of their 2 bytes.
constexpr std::size_t kNoLimit = std::numeric_limits<std::int16_t>::max();
// A float of a key above it, or below its negative, is kept with a warning
// (docs/specs/formatos/modelos-bmd.md, "Leitura passo a passo", of the knowledge center). Besides the one
// file with a key that is not finite, the real keys stay below 77,859.
constexpr std::int32_t kLargestKeyNumber = 1'000'000;
constexpr std::array<std::string_view, 3> kComponentNames{"X", "Y", "Z"};
// The most warnings about the numbers of the keys that one model lists one by one; the others are only
// counted. A rule of the Nexum's own: a file full of such numbers would otherwise give millions of warnings,
// more than the memory and the index of the cache hold. The one real model with such numbers gives 2.
constexpr std::size_t kMostKeyWarnings = 100;

// The counts.

// A count of the body: never negative and, where the original game has a limit, at most that.
[[nodiscard]] Result<std::size_t> CheckCount(std::int16_t count, const std::string& owner,
                                             std::string_view items, std::size_t most) {
    const auto declares = [&] {
        return owner + " declares " + std::to_string(count) + " " + std::string(items);
    };
    if (count < 0) {
        return MakeError(declares());
    }
    const auto value = static_cast<std::size_t>(count);
    if (value > most) {
        return MakeError(declares() + ", more than the " + std::to_string(most) + " of the original game");
    }
    return value;
}

// Reads `count` items of `itemSize` bytes each, after checking that they fit in the bytes that are left and
// before reserving any memory for them. The reading of an item of fixed size never fails after that check, so
// it names its parts only by their kind ("the vertices"); a reason found in an item names it by its index.
template <typename Item, typename ReadOne>
[[nodiscard]] Result<void> ReadList(ByteReader& reader, std::size_t count, std::size_t itemSize,
                                    const std::string& what, std::vector<Item>& items, ReadOne readOne) {
    if (auto fits = reader.CheckFits(count, itemSize, what); !fits) {
        return fits;
    }
    items.reserve(count);
    for (std::size_t index = 0; index < count; ++index) {
        auto item = readOne(reader, index);
        if (!item) {
            return tl::unexpected(item.error());
        }
        items.push_back(std::move(*item));
    }
    return {};
}

// The values.

// A text of 32 bytes, kept up to its first zero, or whole when it has none.
[[nodiscard]] Result<std::string> ReadText(ByteReader& reader, std::string_view what) {
    const auto bytes = reader.ReadBytes(kTextSize, what);
    if (!bytes) {
        return tl::unexpected(bytes.error());
    }
    std::string text;
    std::transform(bytes->begin(), std::ranges::find(*bytes, std::byte{0}), std::back_inserter(text),
                   [](std::byte byte) { return static_cast<char>(byte); });
    return text;
}

[[nodiscard]] bool IsFinite(const Vec2& value) noexcept {
    return std::isfinite(value.x) && std::isfinite(value.y);
}

[[nodiscard]] bool IsFinite(const Vec3& value) noexcept {
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}

// A vertex, a normal or a UV that is not finite refuses the model, as docs/specs/formatos/modelos-bmd.md
// ("Leitura passo a passo") of the knowledge center asks: no real model has one.
[[nodiscard]] tl::unexpected<nexum::core::Error> NotFinite(const std::string& what) {
    return MakeError(what + " is not a finite number");
}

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

[[nodiscard]] Result<Vec3> ReadVec3(ByteReader& reader, std::string_view what) {
    return ReadFloats<3>(reader, what).map([](const auto& values) {
        return Vec3{values[0], values[1], values[2]};
    });
}

// The header.

struct BodyCounts {
    std::size_t meshes = 0;
    std::size_t bones = 0;
    std::size_t actions = 0;
};

// The name and the three counts, which are checked only after all of them are read.
[[nodiscard]] Result<BodyCounts> ReadHeader(ByteReader& reader, SourceModel& model) {
    auto name = ReadText(reader, "the name of the model");
    if (!name) {
        return tl::unexpected(name.error());
    }
    model.name = std::move(*name);
    std::array<std::int16_t, 3> counts{};
    constexpr std::array<std::string_view, 3> kFields{"the mesh count", "the bone count", "the action count"};
    for (std::size_t field = 0; field < counts.size(); ++field) {
        const auto count = reader.Read<std::int16_t>(kFields[field]);
        if (!count) {
            return tl::unexpected(count.error());
        }
        counts[field] = *count;
    }
    const auto meshes = CheckCount(counts[0], "the model", "meshes", kMostSourceMeshes);
    if (!meshes) {
        return tl::unexpected(meshes.error());
    }
    const auto bones = CheckCount(counts[1], "the model", "bones", kMostSourceBones);
    if (!bones) {
        return tl::unexpected(bones.error());
    }
    const auto actions = CheckCount(counts[2], "the model", "actions", kNoLimit);
    if (!actions) {
        return tl::unexpected(actions.error());
    }
    return BodyCounts{.meshes = *meshes, .bones = *bones, .actions = *actions};
}

// The meshes.

struct MeshCounts {
    std::size_t vertices = 0;
    std::size_t normals = 0;
    std::size_t uvs = 0;
    std::size_t triangles = 0;
    std::int16_t texture = 0;
};

// The header of a mesh: the four counts, checked only after the texture index is read, and the index.
[[nodiscard]] Result<MeshCounts> ReadMeshHeader(ByteReader& reader, const std::string& mesh) {
    std::array<std::int16_t, 5> values{};
    constexpr std::array<std::string_view, 5> kFields{"the vertex count of ", "the normal count of ",
                                                      "the UV count of ", "the triangle count of ",
                                                      "the texture index of "};
    for (std::size_t field = 0; field < values.size(); ++field) {
        const auto value = reader.Read<std::int16_t>(std::string(kFields[field]) + mesh);
        if (!value) {
            return tl::unexpected(value.error());
        }
        values[field] = *value;
    }
    constexpr std::array<std::string_view, 4> kItems{"vertices", "normals", "UVs", "triangles"};
    constexpr std::array<std::size_t, 4> kMost{kMostSourceVerticesPerMesh, kNoLimit, kNoLimit, kNoLimit};
    std::array<std::size_t, 4> counts{};
    for (std::size_t field = 0; field < counts.size(); ++field) {
        const auto count = CheckCount(values[field], mesh, kItems[field], kMost[field]);
        if (!count) {
            return tl::unexpected(count.error());
        }
        counts[field] = *count;
    }
    return MeshCounts{.vertices = counts[0],
                      .normals = counts[1],
                      .uvs = counts[2],
                      .triangles = counts[3],
                      .texture = values[4]};
}

// The items of a mesh. Each reader receives the name of its mesh only for a reason.

[[nodiscard]] Result<SourceVertex> ReadVertex(ByteReader& reader, std::size_t index,
                                              const std::string& mesh) {
    constexpr std::string_view kKind = "the vertices";
    const auto bone = reader.Read<std::int16_t>(kKind);
    if (!bone) {
        return tl::unexpected(bone.error());
    }
    if (auto padding = reader.Skip(kBonePadding, kKind); !padding) {
        return tl::unexpected(padding.error());
    }
    const auto position = ReadVec3(reader, kKind);
    if (!position) {
        return tl::unexpected(position.error());
    }
    if (!IsFinite(*position)) {
        return NotFinite("the position of " + Numbered("vertex", index) + " of " + mesh);
    }
    return SourceVertex{.bone = *bone, .position = *position};
}

[[nodiscard]] Result<SourceNormal> ReadNormal(ByteReader& reader, std::size_t index,
                                              const std::string& mesh) {
    constexpr std::string_view kKind = "the normals";
    const auto bone = reader.Read<std::int16_t>(kKind);
    if (!bone) {
        return tl::unexpected(bone.error());
    }
    if (auto padding = reader.Skip(kBonePadding, kKind); !padding) {
        return tl::unexpected(padding.error());
    }
    const auto normal = ReadVec3(reader, kKind);
    if (!normal) {
        return tl::unexpected(normal.error());
    }
    if (auto tail = reader.Skip(kNormalTail, kKind); !tail) {
        return tl::unexpected(tail.error());
    }
    if (!IsFinite(*normal)) {
        return NotFinite(Numbered("normal", index) + " of " + mesh);
    }
    return SourceNormal{.bone = *bone, .normal = *normal};
}

[[nodiscard]] Result<Vec2> ReadUv(ByteReader& reader, std::size_t index, const std::string& mesh) {
    const auto values = ReadFloats<2>(reader, "the UVs");
    if (!values) {
        return tl::unexpected(values.error());
    }
    const Vec2 uv{(*values)[0], (*values)[1]};
    if (!IsFinite(uv)) {
        return NotFinite(Numbered("UV", index) + " of " + mesh);
    }
    return uv;
}

// The first 3 of the 4 indices of a kind.
[[nodiscard]] Result<void> ReadCornerIndices(ByteReader& reader, std::array<std::int16_t, 3>& corners) {
    std::array<std::int16_t, kIndicesPerKind> indices{};
    for (std::int16_t& index : indices) {
        const auto read = reader.Read<std::int16_t>("the triangles");
        if (!read) {
            return tl::unexpected(read.error());
        }
        index = *read;
    }
    std::copy_n(indices.begin(), corners.size(), corners.begin());
    return {};
}

[[nodiscard]] Result<SourceTriangle> ReadTriangle(ByteReader& reader, std::size_t index,
                                                  const std::string& mesh) {
    constexpr std::string_view kKind = "the triangles";
    const auto corners = reader.Read<std::int8_t>(kKind);
    if (!corners) {
        return tl::unexpected(corners.error());
    }
    if (auto padding = reader.Skip(kCornerPadding, kKind); !padding) {
        return tl::unexpected(padding.error());
    }
    if (*corners != kTriangleCorners) {
        return MakeError(Numbered("triangle", index) + " of " + mesh + " has " +
                         std::to_string(static_cast<int>(*corners)) + " corners, not 3");
    }
    SourceTriangle triangle;
    for (auto* kind : {&triangle.vertices, &triangle.normals, &triangle.uvs}) {
        if (auto read = ReadCornerIndices(reader, *kind); !read) {
            return tl::unexpected(read.error());
        }
    }
    if (auto tail = reader.Skip(kTriangleTail, kKind); !tail) {
        return tl::unexpected(tail.error());
    }
    return triangle;
}

// The index of the texture is that of a mesh of the model: of the mesh itself in every real model.
[[nodiscard]] Result<void> CheckTextureIndex(std::int16_t texture, std::size_t meshIndex,
                                             std::size_t meshCount, std::vector<std::string>& warnings) {
    const std::string gives =
        Numbered("mesh", meshIndex) + " gives the texture index " + std::to_string(texture);
    if (texture < 0 || static_cast<std::size_t>(texture) >= meshCount) {
        return MakeError(gives + ", but the model has " + Counted(meshCount, "mesh", "meshes"));
    }
    if (static_cast<std::size_t>(texture) != meshIndex) {
        warnings.push_back(gives + ", which is not its own");
    }
    return {};
}

[[nodiscard]] Result<void> ReadMeshItems(ByteReader& reader, const MeshCounts& counts,
                                         const std::string& name, SourceMesh& mesh) {
    const auto withName = [&name](auto readOne) {
        return [&name, readOne](ByteReader& from, std::size_t index) { return readOne(from, index, name); };
    };
    if (auto vertices = ReadList(reader, counts.vertices, kVertexSize, "the vertices of " + name,
                                 mesh.vertices, withName(ReadVertex));
        !vertices) {
        return vertices;
    }
    if (auto normals = ReadList(reader, counts.normals, kNormalSize, "the normals of " + name, mesh.normals,
                                withName(ReadNormal));
        !normals) {
        return normals;
    }
    if (auto uvs = ReadList(reader, counts.uvs, kUvSize, "the UVs of " + name, mesh.uvs, withName(ReadUv));
        !uvs) {
        return uvs;
    }
    return ReadList(reader, counts.triangles, kTriangleSize, "the triangles of " + name, mesh.triangles,
                    withName(ReadTriangle));
}

[[nodiscard]] Result<SourceMesh> ReadMesh(ByteReader& reader, std::size_t index, std::size_t meshCount,
                                          std::vector<std::string>& warnings) {
    const std::string name = Numbered("mesh", index);
    const auto counts = ReadMeshHeader(reader, name);
    if (!counts) {
        return tl::unexpected(counts.error());
    }
    SourceMesh mesh;
    mesh.texture = counts->texture;
    if (auto items = ReadMeshItems(reader, *counts, name, mesh); !items) {
        return tl::unexpected(items.error());
    }
    auto textureName = ReadText(reader, "the texture name of " + name);
    if (!textureName) {
        return tl::unexpected(textureName.error());
    }
    mesh.textureName = std::move(*textureName);
    if (auto texture = CheckTextureIndex(mesh.texture, index, meshCount, warnings); !texture) {
        return tl::unexpected(texture.error());
    }
    return mesh;
}

// The actions.

// The positions of the root that follow a locked action with keys are skipped: the positions of the root in
// the keys of its bone already give its movement.
[[nodiscard]] Result<SourceAction> ReadAction(ByteReader& reader, std::size_t index, std::size_t firstKey) {
    const std::string name = Numbered("action", index);
    const auto keys = reader.Read<std::int16_t>("the key count of " + name);
    if (!keys) {
        return tl::unexpected(keys.error());
    }
    const auto lock = reader.Read<std::uint8_t>("the root lock of " + name);
    if (!lock) {
        return tl::unexpected(lock.error());
    }
    const auto keyCount = CheckCount(*keys, name, "keys", kNoLimit);
    if (!keyCount) {
        return tl::unexpected(keyCount.error());
    }
    if (*lock != 0 && *keyCount > 0) {
        if (auto skipped = reader.Skip(*keyCount * kVec3Size, "the root positions of " + name); !skipped) {
            return tl::unexpected(skipped.error());
        }
    }
    return SourceAction{
        .keyCount = static_cast<std::uint16_t>(*keyCount), .lockRoot = *lock != 0, .firstKey = firstKey};
}

[[nodiscard]] Result<void> ReadActions(ByteReader& reader, std::size_t count, SourceModel& model) {
    std::size_t firstKey = 0;
    return ReadList(reader, count, kActionHeaderSize, "the actions", model.actions,
                    [&firstKey](ByteReader& from, std::size_t index) {
                        auto action = ReadAction(from, index, firstKey);
                        if (action) {
                            firstKey += action->keyCount;
                        }
                        return action;
                    });
}

// The bones.

// The parent of a bone is -1 or another bone of the model.
[[nodiscard]] Result<void> CheckParent(std::int16_t parent, std::size_t index, std::size_t boneCount) {
    const std::string name = Numbered("bone", index);
    if (parent >= 0 && static_cast<std::size_t>(parent) == index) {
        return MakeError(name + " is its own parent");
    }
    if (parent < -1 || (parent >= 0 && static_cast<std::size_t>(parent) >= boneCount)) {
        return MakeError(name + " has the parent " + std::to_string(parent) + ", but the model has " +
                         Counted(boneCount, "bone", "bones"));
    }
    return {};
}

// The warnings about the numbers of the keys of one model: the first kMostKeyWarnings, one by one, and then
// only how many more there are.
struct KeyWarnings {
    std::vector<std::string> listed;
    std::size_t more = 0;

    // The text is made only for a warning that is listed.
    template <typename MakeText>
    void Add(const MakeText& makeText) {
        if (listed.size() < kMostKeyWarnings) {
            listed.push_back(makeText());
        } else {
            ++more;
        }
    }

    // Moves the listed warnings to the end of `warnings`, and then the one with how many more there are.
    void MoveTo(std::vector<std::string>& warnings) {
        std::ranges::move(listed, std::back_inserter(warnings));
        listed.clear();
        if (more > 0) {
            warnings.push_back(
                "the keys have " + Counted(more, "more component that is", "more components that are") +
                " not finite or above " + std::to_string(kLargestKeyNumber) + " or below -" +
                std::to_string(kLargestKeyNumber) + ", treated in the same way and not listed one by one");
        }
    }
};

// Where a key is, for a warning.
struct KeyPlace {
    std::string_view kind;
    std::size_t action = 0;
    const std::string& bone;
};

[[nodiscard]] std::string ComponentOfKey(int component, std::size_t key, const KeyPlace& place) {
    return "the component " + std::string(kComponentNames.at(static_cast<std::size_t>(component))) + " of " +
           std::string(place.kind) + " of " + Numbered("key", key) + " of " +
           Numbered("action", place.action) + " of " + place.bone;
}

// What a float of a key that is not finite becomes.
struct Replacement {
    float value = 0.0F;
    // Where the value came from, for the warning.
    std::string from;
};

// The one of the key before it; in key 0, the one of the first next key where it is finite, or 0.
[[nodiscard]] Replacement ReplacementOf(std::span<const Vec3> keys, std::size_t key, int component) {
    if (key > 0) {
        return {keys[key - 1][component], "takes the value of " + Numbered("key", key - 1)};
    }
    for (std::size_t next = 1; next < keys.size(); ++next) {
        if (std::isfinite(keys[next][component])) {
            return {keys[next][component], "takes the value of " + Numbered("key", next)};
        }
    }
    return {0.0F, "becomes 0"};
}

// The keys of one kind of one action (docs/specs/formatos/modelos-bmd.md, "Leitura passo a passo" and
// "Cuidados com os arquivos reais", of the knowledge center). A float that is not finite is replaced, and a
// float above the largest key number, or below its negative, is kept. Each gives a warning. The original game
// reads the keys without checking them; the one real model with such a float has no meshes, and the game
// never opens it.
void CheckKeyNumbers(std::span<Vec3> keys, const KeyPlace& place, KeyWarnings& warnings) {
    for (std::size_t key = 0; key < keys.size(); ++key) {
        for (int component = 0; component < Vec3::length(); ++component) {
            float& value = keys[key][component];
            if (!std::isfinite(value)) {
                const Replacement replacement = ReplacementOf(keys, key, component);
                value = replacement.value;
                warnings.Add([&] {
                    return ComponentOfKey(component, key, place) + " is not a finite number, and " +
                           replacement.from;
                });
            }
            if (std::fabs(value) > static_cast<float>(kLargestKeyNumber)) {
                warnings.Add([&] {
                    return ComponentOfKey(component, key, place) + " is above " +
                           std::to_string(kLargestKeyNumber) + " or below -" +
                           std::to_string(kLargestKeyNumber) + ", and is kept as it is";
                });
            }
        }
    }
}

// The keys of one kind of one action, one after the other. Their bytes were checked before.
[[nodiscard]] Result<void> ReadKeys(ByteReader& reader, std::size_t keyCount, const KeyPlace& place,
                                    std::vector<Vec3>& keys, KeyWarnings& warnings) {
    const std::size_t first = keys.size();
    for (std::size_t key = 0; key < keyCount; ++key) {
        const auto value = ReadVec3(reader, "the keys");
        if (!value) {
            return tl::unexpected(value.error());
        }
        keys.push_back(*value);
    }
    CheckKeyNumbers(std::span<Vec3>(keys).subspan(first), place, warnings);
    return {};
}

// For each action with keys: its positions and then its rotations.
[[nodiscard]] Result<void> ReadBoneKeys(ByteReader& reader, const std::vector<SourceAction>& actions,
                                        const std::string& name, SourceBone& bone, KeyWarnings& warnings) {
    const std::size_t keyCount = actions.empty() ? 0 : actions.back().firstKey + actions.back().keyCount;
    if (auto fits = reader.CheckFits(keyCount, kKeySize, "the keys of " + name); !fits) {
        return fits;
    }
    bone.positions.reserve(keyCount);
    bone.rotations.reserve(keyCount);
    for (std::size_t index = 0; index < actions.size(); ++index) {
        const std::size_t keys = actions[index].keyCount;
        if (auto positions = ReadKeys(reader, keys, {"the position", index, name}, bone.positions, warnings);
            !positions) {
            return positions;
        }
        if (auto rotations = ReadKeys(reader, keys, {"the rotation", index, name}, bone.rotations, warnings);
            !rotations) {
            return rotations;
        }
    }
    return {};
}

[[nodiscard]] Result<SourceBone> ReadBone(ByteReader& reader, std::size_t index, std::size_t boneCount,
                                          const std::vector<SourceAction>& actions, KeyWarnings& warnings) {
    const std::string name = Numbered("bone", index);
    const auto first = reader.Read<std::int8_t>("the first byte of " + name);
    if (!first) {
        return tl::unexpected(first.error());
    }
    SourceBone bone;
    if (*first != 0) {
        bone.empty = true;
        return bone;
    }
    auto text = ReadText(reader, "the name of " + name);
    if (!text) {
        return tl::unexpected(text.error());
    }
    bone.name = std::move(*text);
    const auto parent = reader.Read<std::int16_t>("the parent of " + name);
    if (!parent) {
        return tl::unexpected(parent.error());
    }
    if (auto checked = CheckParent(*parent, index, boneCount); !checked) {
        return tl::unexpected(checked.error());
    }
    bone.parent = *parent;
    if (auto keys = ReadBoneKeys(reader, actions, name, bone, warnings); !keys) {
        return tl::unexpected(keys.error());
    }
    return bone;
}

// The body.

[[nodiscard]] Result<void> ReadParts(ByteReader& reader, const BodyCounts& counts, SourceModel& model) {
    if (auto meshes = ReadList(reader, counts.meshes, kSmallestMesh, "the meshes", model.meshes,
                               [&counts, &model](ByteReader& from, std::size_t index) {
                                   return ReadMesh(from, index, counts.meshes, model.warnings);
                               });
        !meshes) {
        return meshes;
    }
    if (auto actions = ReadActions(reader, counts.actions, model); !actions) {
        return actions;
    }
    KeyWarnings keyWarnings;
    if (auto bones = ReadList(reader, counts.bones, kSmallestBone, "the bones", model.bones,
                              [&counts, &model, &keyWarnings](ByteReader& from, std::size_t index) {
                                  return ReadBone(from, index, counts.bones, model.actions, keyWarnings);
                              });
        !bones) {
        return bones;
    }
    keyWarnings.MoveTo(model.warnings);
    return {};
}

[[nodiscard]] Result<SourceModel> ReadAndCheck(std::span<const std::byte> body) {
    ByteReader reader(body);
    SourceModel model;
    const auto counts = ReadHeader(reader, model);
    if (!counts) {
        return tl::unexpected(counts.error());
    }
    if (auto parts = ReadParts(reader, *counts, model); !parts) {
        return tl::unexpected(parts.error());
    }
    if (auto hierarchy = CheckHierarchy(model); !hierarchy) {
        return tl::unexpected(hierarchy.error());
    }
    if (auto triangles = CheckTriangles(model); !triangles) {
        return tl::unexpected(triangles.error());
    }
    // In the real models only the 65 files of one folder have them, from 4 to 16 bytes.
    model.trailingBytes = reader.Remaining();
    if (model.trailingBytes > 0) {
        model.warnings.push_back("the body has " + BytesText(model.trailingBytes) +
                                 " after the last bone, from byte " + std::to_string(reader.Offset()));
    }
    return model;
}

} // namespace

Result<SourceModel> ReadModelBody(std::span<const std::byte> body) {
    auto model = ReadAndCheck(body);
    if (!model) {
        return MakeError("in the body, " + model.error().message);
    }
    return model;
}

} // namespace muimport::formats
