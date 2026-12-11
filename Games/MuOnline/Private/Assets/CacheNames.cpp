#include "Mu/Assets/CacheNames.hpp"

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Core/Assert.hpp"

namespace mu::assets {

namespace {

constexpr std::string_view kModelsFolder = "models/";
constexpr std::string_view kModelEnding = ".nxmodel";
constexpr std::string_view kTexturesFolder = "textures/";
constexpr std::string_view kTextureEnding = ".ktx2";

} // namespace

std::string SmallAsciiLetters(std::string_view text) {
    std::string small(text);
    for (char& letter : small) {
        if (letter >= 'A' && letter <= 'Z') {
            letter = static_cast<char>(letter - 'A' + 'a');
        }
    }
    return small;
}

std::string ModelCacheName(std::string_view name) {
    return std::string(kModelsFolder) + SmallAsciiLetters(name) + std::string(kModelEnding);
}

std::string TextureCacheName(std::string_view name) {
    return std::string(kTexturesFolder) + SmallAsciiLetters(name) + std::string(kTextureEnding);
}

nexum::core::Result<std::string> ModelPathOf(std::string_view name) {
    std::string path = ModelCacheName(name);
    if (auto checked = nexum::assets::CheckCachePath(path, "the model " + path); !checked) {
        return tl::unexpected(checked.error());
    }
    return path;
}

std::string_view ModelNameOf(std::string_view path) {
    NEXUM_ASSERT(path.starts_with(kModelsFolder) && path.ends_with(kModelEnding));
    return path.substr(kModelsFolder.size(), path.size() - kModelsFolder.size() - kModelEnding.size());
}

nexum::core::Result<std::string> TextureFolderPathOf(std::string_view name) {
    std::string path = std::string(kTexturesFolder) + SmallAsciiLetters(name);
    if (auto checked = nexum::assets::CheckCachePath(path, "the folder of textures " + path); !checked) {
        return tl::unexpected(checked.error());
    }
    return path;
}

std::string TextureFolderOfModel(std::string_view name) {
    const std::size_t slash = name.rfind('/');
    if (slash == std::string_view::npos) {
        return std::string(kTexturesFolder.substr(0, kTexturesFolder.size() - 1));
    }
    return std::string(kTexturesFolder) + SmallAsciiLetters(name.substr(0, slash));
}

bool CanLookForTexture(std::string_view texture) {
    return texture.find_first_of("/\\:") == std::string_view::npos && texture != "." && texture != "..";
}

std::string TexturePathIn(std::string_view folder, std::string_view texture) {
    NEXUM_ASSERT(CanLookForTexture(texture));
    return std::string(folder) + "/" + SmallAsciiLetters(texture) + std::string(kTextureEnding);
}

std::vector<std::string> TexturePathsIn(std::span<const std::string> folders, std::string_view texture) {
    std::vector<std::string> paths;
    if (!CanLookForTexture(texture)) {
        return paths;
    }
    paths.reserve(folders.size());
    for (const std::string& folder : folders) {
        paths.push_back(TexturePathIn(folder, texture));
    }
    return paths;
}

} // namespace mu::assets
