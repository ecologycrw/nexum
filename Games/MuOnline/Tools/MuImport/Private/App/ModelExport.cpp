#include "MuImport/App/ModelExport.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Mu/Assets/MaterialTags.hpp"
#include "MuImport/App/CacheNames.hpp"
#include "MuImport/Output/GltfExport.hpp"
#include "MuImport/Output/KeyPose.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Assets/Texture.hpp"
#include "Nexum/Core/Assert.hpp"

namespace muimport::app {

namespace {

namespace assets = nexum::assets;
namespace core = nexum::core;

constexpr std::string_view kModelsFolder = "models/";
constexpr std::string_view kModelEnding = ".nxmodel";
constexpr std::string_view kTexturesFolder = "textures/";
constexpr std::string_view kTextureEnding = ".ktx2";

// The largest texture of the cache, in bytes: its pixels start at byte 316 (Nexum/Assets/Texture.hpp), and
// its image has at most kLargestTextureSide pixels on each side, of 4 bytes each.
constexpr std::size_t kTexturePixelsStart = 316;
constexpr std::size_t kLargestCacheTexture =
    kTexturePixelsStart + (std::size_t{assets::kLargestTextureSide} * assets::kLargestTextureSide * 4);

constexpr std::string_view kWithoutImage = "the material goes without an image";

// "1 mesh" or "2 meshes".
[[nodiscard]] std::string Counted(std::size_t count, std::string_view one, std::string_view many) {
    return std::to_string(count) + " " + std::string(count == 1 ? one : many);
}

// The meshes whose material has the mark of the prefix hid: without a texture, and hidden in the game.
[[nodiscard]] std::vector<bool> HiddenMeshes(const assets::Model& model) {
    std::vector<bool> hidden;
    hidden.reserve(model.meshes.size());
    for (const assets::ModelMesh& mesh : model.meshes) {
        hidden.push_back((model.materials[mesh.material].tags & mu::assets::kMaterialHiddenMesh) != 0U);
    }
    return hidden;
}

[[nodiscard]] std::string HiddenLine(std::size_t hidden) {
    if (hidden == 0) {
        return "No mesh has the prefix hid.";
    }
    return Counted(hidden, "mesh", "meshes") + " with the prefix hid " + (hidden == 1 ? "stays" : "stay") +
           " out of the glTF.";
}

// Whether the name of a texture can be looked for in a folder of the cache without leaving it.
[[nodiscard]] bool IsLookedFor(std::string_view texture) {
    return texture.find_first_of("/\\:") == std::string_view::npos && texture != "." && texture != "..";
}

// "a", "a or b", "a, b or c".
[[nodiscard]] std::string OneOf(const std::vector<std::string>& paths) {
    std::string text;
    for (std::size_t at = 0; at < paths.size(); ++at) {
        if (at > 0) {
            text += at + 1 == paths.size() ? " or " : ", ";
        }
        text += paths[at];
    }
    return text;
}

// The search of the textures of the materials in the glTF.
class TextureSearch {
public:
    TextureSearch(const output::CacheFolder& cache, std::span<const std::string> folders,
                  output::GltfOptions& options, ModelExport& result)
        : m_cache(cache), m_folders(folders), m_options(options), m_result(result) {}

    // Looks for the texture of the material, in the order of the folders, and keeps the first one found.
    void Find(std::size_t material, std::string_view texture) {
        const std::string about =
            "the texture " + std::string(texture) + " of the material " + std::to_string(material);
        if (!IsLookedFor(texture)) {
            m_result.lines.push_back("Warning: " + about +
                                     " is not looked for, because its name has \"/\", \"\\\" or \":\", or is "
                                     "\".\" or \"..\": " +
                                     std::string(kWithoutImage) + ".");
            return;
        }
        if (m_folders.empty()) {
            m_result.lines.push_back("Warning: " + about +
                                     " is not looked for, because no folder was given with --textures: " +
                                     std::string(kWithoutImage) + ".");
            return;
        }
        std::vector<std::string> tried;
        for (const std::string& folder : m_folders) {
            const std::string path = folder + "/" + SmallAsciiLetters(texture) + std::string(kTextureEnding);
            if (TryPath(material, about, path)) {
                return;
            }
            tried.push_back(path);
        }
        m_result.lines.push_back("Warning: " + about + " is not in " + OneOf(tried) + ": " +
                                 std::string(kWithoutImage) + ".");
    }

private:
    // Whether the search ends at `path`: with the texture, or with an error when the cache has a texture
    // there that cannot be used.
    [[nodiscard]] bool TryPath(std::size_t material, const std::string& about, const std::string& path) {
        if (auto checked = assets::CheckCachePath(path, "the path " + path); !checked) {
            m_result.errors.push_back(about + " cannot be looked for: " + checked.error().message + "; " +
                                      std::string(kWithoutImage));
            return true;
        }
        const auto known = std::ranges::find(m_found, path);
        if (known != m_found.end()) {
            m_options.textureOfMaterial[material] =
                static_cast<std::size_t>(std::distance(m_found.begin(), known));
            return true;
        }
        const auto bytes = m_cache.ReadResult(path, kLargestCacheTexture);
        if (!bytes) {
            m_result.errors.push_back(about + " cannot be read: " + bytes.error().message + "; " +
                                      std::string(kWithoutImage));
            return true;
        }
        if (!*bytes) {
            return false;
        }
        auto texture = assets::ParseTexture(**bytes);
        if (!texture) {
            m_result.errors.push_back(about + ", " + path + ", is not valid: " + texture.error().message +
                                      "; " + std::string(kWithoutImage));
            return true;
        }
        m_found.push_back(path);
        m_options.textures.push_back(std::move(*texture));
        m_options.textureOfMaterial[material] = m_options.textures.size() - 1;
        return true;
    }

    const output::CacheFolder& m_cache;
    std::span<const std::string> m_folders;
    output::GltfOptions& m_options;
    ModelExport& m_result;
    // The path of each texture of the options, in the same order.
    std::vector<std::string> m_found;
};

// The warnings about the glTF itself.
void AddWarnings(const output::GltfFile& file, ModelExport& result) {
    if (file.zeroNormals > 0) {
        result.lines.push_back("Warning: " + Counted(file.zeroNormals, "normal", "normals") +
                               " of length 0 " + (file.zeroNormals == 1 ? "points" : "point") +
                               " up, (0, 1, 0), in the glTF.");
    }
    if (const std::optional<std::string> warning =
            output::ApproximateNormalWarning(file.approximateNormals)) {
        result.lines.push_back("Warning: " + *warning + ".");
    }
    if (file.animations > 0) {
        result.lines.push_back("Warning: the animations play at 10 keys per second, only to check the model: "
                               "this is not the speed of the game.");
    }
}

} // namespace

core::Result<std::string> ModelPathOf(std::string_view name) {
    std::string path = std::string(kModelsFolder) + SmallAsciiLetters(name) + std::string(kModelEnding);
    if (auto checked = assets::CheckCachePath(path, "the model " + path); !checked) {
        return tl::unexpected(checked.error());
    }
    return path;
}

core::Result<std::string> TextureFolderPathOf(std::string_view name) {
    std::string path = std::string(kTexturesFolder) + SmallAsciiLetters(name);
    if (auto checked = assets::CheckCachePath(path, "the folder of textures " + path); !checked) {
        return tl::unexpected(checked.error());
    }
    return path;
}

core::Result<ModelExport> ExportModel(const output::CacheFolder& cache, std::string_view model,
                                      std::span<const std::string> textureFolders) {
    NEXUM_ASSERT(model.starts_with(kModelsFolder) && model.ends_with(kModelEnding));
    const auto bytes = cache.ReadResult(model, kLargestCacheModel);
    if (!bytes) {
        return tl::unexpected(bytes.error());
    }
    if (!*bytes) {
        return core::MakeError("the cache has no model " + std::string(model) +
                               ": import the installation first, or check the name of the model");
    }
    const auto parsed = assets::ParseModel(**bytes);
    if (!parsed) {
        return core::MakeError("the model " + std::string(model) +
                               " of the cache is not valid: " + parsed.error().message);
    }

    ModelExport result;
    output::GltfOptions options;
    options.name = std::string(
        model.substr(kModelsFolder.size(), model.size() - kModelsFolder.size() - kModelEnding.size()));
    options.leftOut = HiddenMeshes(*parsed);
    result.lines.push_back(HiddenLine(static_cast<std::size_t>(std::ranges::count(options.leftOut, true))));
    options.textureOfMaterial.resize(parsed->materials.size());
    TextureSearch search(cache, textureFolders, options, result);
    for (const std::size_t material : output::MaterialsInGltf(*parsed, options.leftOut)) {
        search.Find(material, parsed->materials[material].texture);
    }

    auto file = output::ExportGltf(*parsed, options);
    if (!file) {
        return tl::unexpected(file.error());
    }
    AddWarnings(*file, result);
    result.glb = std::move(file->bytes);
    result.bones = parsed->bones.size();
    result.meshes = file->meshes;
    result.animations = file->animations;
    result.images = file->images;
    return result;
}

} // namespace muimport::app
