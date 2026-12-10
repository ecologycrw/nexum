#pragma once

// The counts of a model that the report adds up (CA-12 and CA-15 of slice 3): what the knowledge center
// measured in the real models (docs/specs/formatos/modelos-bmd.md, "Visão geral", "Cuidados com os arquivos
// reais" and "Osso da normal"; docs/specs/formatos/texturas-ozj-ozt.md, "Texture Script" and "Medições e
// casos incomuns"), counted in each model that the importer converts. The index of the cache keeps them in
// the entry of the model, so the report stays whole when the model is not converted again.

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

#include "MuImport/Formats/Model/SourceModel.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Assets/Model.hpp"

namespace muimport::convert {

// The model files of each version: 1 in its model.
inline constexpr std::string_view kCountPlainVersion = "models of version 0x0A";
inline constexpr std::string_view kCountMapCipherVersion = "models of version 0x0C";
inline constexpr std::string_view kCountMeshes = "meshes";
// The meshes whose texture name starts with hid, in small letters.
inline constexpr std::string_view kCountHiddenMeshes = "meshes with the prefix hid";
// The meshes with each mark of the letters of the texture name. The mark of R comes also from the exact name
// mu_rgb_lights.jpg, which the next count gives apart.
inline constexpr std::string_view kCountMarkedR = "meshes marked R, or named mu_rgb_lights.jpg";
inline constexpr std::string_view kCountGlowingName = "meshes named mu_rgb_lights.jpg";
inline constexpr std::string_view kCountMarkedH = "meshes marked H";
inline constexpr std::string_view kCountMarkedN = "meshes marked N";
inline constexpr std::string_view kCountMarkedS = "meshes marked S";
inline constexpr std::string_view kCountMarkedDC = "meshes marked DC";
inline constexpr std::string_view kCountMarkedDT = "meshes marked DT";
// The triangles of the file, the ones that the reading discarded included, and these apart.
inline constexpr std::string_view kCountTriangles = "triangles, the discarded ones included";
inline constexpr std::string_view kCountDiscardedTriangles = "triangles discarded";
// The corners of the triangles that stay whose vertex and normal have different bones, and the ones among
// them whose normal is approximate in the glTF (ApproximateNormals.hpp, CountApproximateNormals).
inline constexpr std::string_view kCountDifferentBones =
    "corners whose vertex and normal have different bones";
inline constexpr std::string_view kCountApproximateNormals = "corners with an approximate normal";
// The bones that are not empty and have no parent, but the first one.
inline constexpr std::string_view kCountExtraRoots = "roots after the first";
inline constexpr std::string_view kCountEmptyBones = "empty bones";
// The bones that are not empty and whose parent is an empty bone.
inline constexpr std::string_view kCountEmptyParents = "bones with an empty parent";
// The bones whose parent comes after them.
inline constexpr std::string_view kCountBonesBeforeParent = "bones before their parent";
inline constexpr std::string_view kCountTrailingBytes = "bytes after the last bone";

// Every count of a model, in the order of the report.
inline constexpr std::array<std::string_view, 20> kModelCountNames{
    kCountPlainVersion,
    kCountMapCipherVersion,
    kCountMeshes,
    kCountHiddenMeshes,
    kCountMarkedR,
    kCountGlowingName,
    kCountMarkedH,
    kCountMarkedN,
    kCountMarkedS,
    kCountMarkedDC,
    kCountMarkedDT,
    kCountTriangles,
    kCountDiscardedTriangles,
    kCountDifferentBones,
    kCountApproximateNormals,
    kCountExtraRoots,
    kCountEmptyBones,
    kCountEmptyParents,
    kCountBonesBeforeParent,
    kCountTrailingBytes,
};

// The counts of a model file of `version` whose body ReadModelBody read as `source` and ConvertModel turned
// into `model`, with `approximateNormals` corners whose normal is approximate. Only the counts that are not
// 0, in the order of the bytes of their names, as the index keeps them.
[[nodiscard]] std::vector<nexum::assets::CacheCount> CountModel(std::uint8_t version,
                                                                const formats::SourceModel& source,
                                                                const nexum::assets::Model& model,
                                                                std::size_t approximateNormals);

} // namespace muimport::convert
