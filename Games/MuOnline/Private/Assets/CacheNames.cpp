#include "Mu/Assets/CacheNames.hpp"

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Core/Assert.hpp"

namespace mu::assets {

namespace {

constexpr std::string_view kModelsFolder = "models/";
constexpr std::string_view kModelEnding = ".nxmodel";
constexpr std::string_view kTexturesFolder = "textures/";
constexpr std::string_view kTextureEnding = ".ktx2";
constexpr std::string_view kHeightsFolder = "heights/";
constexpr std::string_view kHeightFieldEnding = ".nxheight";
constexpr std::string_view kAttributesFolder = "attributes/world";
constexpr std::string_view kAttributeGridStart = "/terrain";
constexpr std::string_view kAttributeGridEnding = ".nxcells";
constexpr std::string_view kGroundFolder = "ground/world";
constexpr std::string_view kGroundGridEnding = ".nxtiles";

// The decimal number right after the first `start` of the path. Nothing when the path has no `start`, or no
// number that fits in 32 bits after it.
[[nodiscard]] std::optional<std::uint32_t> NumberAfter(std::string_view path,
                                                       std::string_view start) noexcept {
    const std::size_t at = path.find(start);
    if (at == std::string_view::npos) {
        return std::nullopt;
    }
    const std::string_view rest = path.substr(at + start.size());
    std::uint32_t number = 0;
    // from_chars reads between two pointers and takes no sign for an unsigned number.
    const auto read = std::from_chars(std::to_address(rest.begin()), std::to_address(rest.end()), number);
    if (read.ec != std::errc{}) {
        return std::nullopt;
    }
    return number;
}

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

std::string HeightFieldCacheName(std::string_view name) {
    return std::string(kHeightsFolder) + SmallAsciiLetters(name) + std::string(kHeightFieldEnding);
}

std::string AttributeGridCacheName(std::uint32_t folder, std::uint32_t grid) {
    return std::string(kAttributesFolder) + std::to_string(folder) + std::string(kAttributeGridStart) +
           std::to_string(grid) + std::string(kAttributeGridEnding);
}

std::optional<AttributeGridNumbers> AttributeGridNumbersOf(std::string_view path) {
    const std::optional<std::uint32_t> folder = NumberAfter(path, kAttributesFolder);
    const std::optional<std::uint32_t> grid = NumberAfter(path, kAttributeGridStart);
    // The numbers count only when they give the same path back: that leaves out whatever else the path has.
    if (!folder || !grid || AttributeGridCacheName(*folder, *grid) != path) {
        return std::nullopt;
    }
    return AttributeGridNumbers{.folder = *folder, .grid = *grid};
}

std::string GroundGridCacheName(std::uint32_t folder) {
    return std::string(kGroundFolder) + std::to_string(folder) + std::string(kGroundGridEnding);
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

nexum::core::Result<std::string> ModelPathOfName(std::string_view name, std::string_view who) {
    if (name.empty() || name.ends_with('/')) {
        return nexum::core::MakeError(std::string(who) +
                                      " needs the name of a model, such as monster/monster01, not '" +
                                      std::string(name) + "'");
    }
    auto path = ModelPathOf(name);
    if (!path) {
        return nexum::core::MakeError(std::string(who) +
                                      " needs the name of a model in the cache: " + path.error().message);
    }
    return path;
}

std::optional<std::string_view> ModelNameOfPath(std::string_view path) {
    // The folder ends with "/" and the ending starts with ".", so a path that has both has them apart.
    if (!path.starts_with(kModelsFolder) || !path.ends_with(kModelEnding)) {
        return std::nullopt;
    }
    const std::string_view name = ModelNameOf(path);
    if (!ModelPathOfName(name, "the list of models")) {
        return std::nullopt;
    }
    return name;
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
