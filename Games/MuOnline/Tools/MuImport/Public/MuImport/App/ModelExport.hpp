#pragma once

// The export of a model of the cache to glTF (CA-13 of slice 3): muimport export --cache FOLDER --model NAME
// [--textures FOLDER]... --out FILE. It reads only the cache, so what a person sees in Blender went through
// the formats of the engine. The glTF itself is written by Output/GltfExport.hpp; this part knows the names
// of the cache of MU and the marks of its materials:
// - the model is models/<NAME>.nxmodel, with the ASCII letters of NAME in small letters, as the import
//   names it (CacheNames.hpp);
// - the meshes whose material has the mark of the prefix hid (Mu/Assets/MaterialTags.hpp) stay out;
// - the texture of each material in the glTF is looked for by its name, only in the folders given with
//   --textures, in their order: textures/<FOLDER>/<name>.ktx2, with the ASCII letters of both in small
//   letters. A name with "/", "\" or ":", or that is "." or "..", is not looked for, so the search never
//   leaves the cache. Without a folder, or without finding the texture, the material goes without an image,
//   and the output warns. Choosing the texture by itself, which may depend on the slot, the map and the phase
//   of the server, comes with the viewer (TD-0046).

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "MuImport/Output/CacheFolder.hpp"
#include "Nexum/Core/Result.hpp"

namespace muimport::app {

// The largest model of the cache that the export reads, in bytes: far more than a model converted from a
// source of kLargestSourceFile takes.
inline constexpr std::size_t kLargestCacheModel = std::size_t{1024} * 1024 * 1024;

// The path of the model in the cache, from the name given to the export. Refuses, with the reason, a name
// that does not make a path of the cache (nexum::assets::CheckCachePath).
[[nodiscard]] nexum::core::Result<std::string> ModelPathOf(std::string_view name);

// The path of a folder of textures in the cache, from the name given to the export, without the "/" at the
// end. Refuses, with the reason, a name that does not make a path of the cache.
[[nodiscard]] nexum::core::Result<std::string> TextureFolderPathOf(std::string_view name);

struct ModelExport {
    // The .glb.
    std::vector<std::byte> glb;
    // What the export says about the model, one sentence each, without the line end: the meshes left out, the
    // textures not looked for or not found, and the warnings.
    std::vector<std::string> lines;
    // The errors, one each, without the line end: a texture that the cache has but that could not be read or
    // is not valid. The material goes without an image, and the command ends with 1.
    std::vector<std::string> errors;
    // What the glTF has.
    std::size_t bones = 0;
    std::size_t meshes = 0;
    std::size_t animations = 0;
    std::size_t images = 0;
};

// The glTF of the model at `model`, a path that ModelPathOf gave, with the textures of the folders at
// `textureFolders`, paths that TextureFolderPathOf gave, in order. The glTF names the model by its path,
// without the folder of the models and the ending. Refuses, with the reason, a model that the cache does not
// have, that cannot be read or is not valid, and a glTF that cannot be made.
[[nodiscard]] nexum::core::Result<ModelExport> ExportModel(const output::CacheFolder& cache,
                                                           std::string_view model,
                                                           std::span<const std::string> textureFolders);

} // namespace muimport::app
