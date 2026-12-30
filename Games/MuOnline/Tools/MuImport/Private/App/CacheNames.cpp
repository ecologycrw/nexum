#include "MuImport/App/CacheNames.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"
#include "MuImport/Formats/Height/HeightFile.hpp"
#include "MuImport/Formats/PathNumber.hpp"
#include "MuImport/Formats/Table/TableProfile.hpp"
#include "Nexum/Core/Assert.hpp"

namespace muimport::app {

namespace {

using convert::SourceKind;

// The extension of the models and of the data tables, which only the path tells apart.
constexpr std::string_view kModelExtension = "bmd";
// The extension of the path of the camera at the login, whose only profile is the one of the map 74.
constexpr std::string_view kScriptExtension = "cws";

// A kind of file that the importer opens: its extension in small letters, and, for a texture, the extension
// that the models ask for, which its name in the cache keeps.
struct OpenedKind {
    SourceKind kind;
    std::string_view extension;
    std::string_view askedExtension;
};

constexpr std::array<OpenedKind, 3> kOpenedKinds{{
    {.kind = SourceKind::Model, .extension = kModelExtension, .askedExtension = ""},
    {.kind = SourceKind::JpegTexture, .extension = "ozj", .askedExtension = ".jpg"},
    {.kind = SourceKind::TgaTexture, .extension = "ozt", .askedExtension = ".tga"},
}};

// The extension of the heights of a map, whose kind comes from their folder and not from the extension.
constexpr std::string_view kHeightExtension = "ozb";
// The name of the file of the heights of a map, in small letters.
constexpr std::string_view kHeightFileName = "terrainheight.ozb";

// The extensions of the attributes and of the ground of a map.
constexpr std::string_view kAttributeExtension = "att";
constexpr std::string_view kGroundExtension = "map";
// The parts of the path of both files, in small letters, with the number of the folder after the first and
// the number of the file after the second. The extension and its dot come last.
constexpr std::string_view kTerrainFolderStart = "world";
constexpr std::string_view kTerrainFileStart = "/encterrain";

[[nodiscard]] const OpenedKind& OpenedKindOf(SourceKind kind) noexcept {
    const auto found = std::ranges::find(kOpenedKinds, kind, &OpenedKind::kind);
    NEXUM_ASSERT(found != kOpenedKinds.end());
    return *found;
}

// The kind of the heights of a map for the path World{N}/TerrainHeight.OZB, without case: a folder with the
// mode of a map (formats::HeightModeOfFolder) right below the data folder, and the file in it. Nothing for
// any other path.
[[nodiscard]] std::optional<SourceKind> HeightKindOfPath(std::string_view path) {
    const std::size_t slash = path.find('/');
    if (slash == std::string_view::npos) {
        return std::nullopt;
    }
    // The name of the file has no "/", so a path with more parts is refused here.
    if (mu::assets::SmallAsciiLetters(path.substr(slash + 1)) != kHeightFileName) {
        return std::nullopt;
    }
    const std::optional<formats::HeightMode> mode = formats::HeightModeOfFolder(path.substr(0, slash));
    if (!mode) {
        return std::nullopt;
    }
    return convert::HeightKindOf(*mode);
}

// Takes `start` from the start of `text`. False, without taking anything, when `text` starts with another
// text.
[[nodiscard]] bool TakeText(std::string_view& text, std::string_view start) noexcept {
    if (!text.starts_with(start)) {
        return false;
    }
    text.remove_prefix(start.size());
    return true;
}

// The number of a path at the start of `text`, taken from it, from 1 on. Nothing for 0 and where
// formats::TakePathNumber gives nothing.
[[nodiscard]] std::optional<std::uint32_t> TakeTerrainNumber(std::string_view& text) noexcept {
    const std::optional<std::uint32_t> number = formats::TakePathNumber(text);
    return number && *number != 0 ? number : std::nullopt;
}

// The numbers of the folder and of the file of the path World{N}/EncTerrain{M}.<extension> right below the
// data folder, without case. Nothing for any other path.
[[nodiscard]] std::optional<formats::AttributeFileNumbers> TerrainFileNumbersOf(std::string_view path,
                                                                                std::string_view extension) {
    const std::string small = mu::assets::SmallAsciiLetters(path);
    std::string_view rest = small;
    if (!TakeText(rest, kTerrainFolderStart)) {
        return std::nullopt;
    }
    const std::optional<std::uint32_t> folder = TakeTerrainNumber(rest);
    if (!folder || !TakeText(rest, kTerrainFileStart)) {
        return std::nullopt;
    }
    const std::optional<std::uint32_t> file = TakeTerrainNumber(rest);
    if (!file || !TakeText(rest, ".") || rest != extension) {
        return std::nullopt;
    }
    return formats::AttributeFileNumbers{.folder = *folder, .file = *file};
}

} // namespace

std::string ExtensionOf(std::string_view path) {
    const std::size_t slash = path.rfind('/');
    const std::string_view name = slash == std::string_view::npos ? path : path.substr(slash + 1);
    const std::size_t dot = name.rfind('.');
    if (dot == std::string_view::npos) {
        return {};
    }
    return mu::assets::SmallAsciiLetters(name.substr(dot + 1));
}

std::optional<formats::AttributeFileNumbers> AttributeFileNumbersOf(std::string_view path) {
    return TerrainFileNumbersOf(path, kAttributeExtension);
}

std::optional<std::uint32_t> GroundFileNumberOf(std::string_view path) {
    const auto numbers = TerrainFileNumbersOf(path, kGroundExtension);
    return numbers && numbers->file == numbers->folder ? std::optional(numbers->folder) : std::nullopt;
}

std::optional<SourceKind> SourceKindOf(std::string_view path) {
    const std::string extension = ExtensionOf(path);
    if (extension == kHeightExtension) {
        return HeightKindOfPath(path);
    }
    if (extension == kAttributeExtension) {
        return AttributeFileNumbersOf(path) ? std::optional(SourceKind::Attributes) : std::nullopt;
    }
    if (extension == kGroundExtension) {
        return GroundFileNumberOf(path) ? std::optional(SourceKind::Ground) : std::nullopt;
    }
    if ((extension == kModelExtension || extension == kScriptExtension) && formats::TableIdentityOf(path)) {
        return SourceKind::Table;
    }
    if (extension == kScriptExtension) {
        return SourceKind::ScriptWithoutProfile;
    }
    if (const std::optional<SourceKind> audio = convert::AudioKindOfExtension(extension)) {
        return audio;
    }
    const auto found = std::ranges::find(kOpenedKinds, std::string_view(extension), &OpenedKind::extension);
    if (found == kOpenedKinds.end()) {
        return std::nullopt;
    }
    return found->kind;
}

std::string CacheNameOf(std::string_view source, SourceKind kind) {
    if (kind == SourceKind::Table || kind == SourceKind::ScriptWithoutProfile ||
        convert::AudioExtensionOf(kind)) {
        return {};
    }
    if (convert::HeightModeOf(kind)) {
        NEXUM_ASSERT(ExtensionOf(source) == kHeightExtension);
        // The extension and its dot.
        const std::string_view withoutExtension =
            source.substr(0, source.size() - kHeightExtension.size() - 1);
        return mu::assets::HeightFieldCacheName(withoutExtension);
    }
    if (kind == SourceKind::Attributes) {
        const std::optional<formats::AttributeFileNumbers> numbers = AttributeFileNumbersOf(source);
        NEXUM_ASSERT(numbers.has_value());
        return mu::assets::AttributeGridCacheName(numbers->folder, numbers->file);
    }
    if (kind == SourceKind::Ground) {
        const std::optional<std::uint32_t> number = GroundFileNumberOf(source);
        NEXUM_ASSERT(number.has_value());
        return mu::assets::GroundGridCacheName(*number);
    }
    const OpenedKind& opened = OpenedKindOf(kind);
    NEXUM_ASSERT(ExtensionOf(source) == opened.extension);
    // The extension and its dot.
    const std::string_view withoutExtension = source.substr(0, source.size() - opened.extension.size() - 1);
    if (kind == SourceKind::Model) {
        return mu::assets::ModelCacheName(withoutExtension);
    }
    return mu::assets::TextureCacheName(std::string(withoutExtension) + std::string(opened.askedExtension));
}

std::vector<std::vector<std::size_t>> SameNames(std::span<const std::string> names) {
    // The positions in the order of the names, so the same names come together; the same names keep the
    // order of the list.
    std::vector<std::size_t> order(names.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    std::ranges::stable_sort(order, {}, [names](std::size_t at) -> const std::string& { return names[at]; });

    std::vector<std::vector<std::size_t>> same(names.size());
    std::size_t first = 0;
    while (first < order.size()) {
        std::size_t last = first + 1;
        while (last < order.size() && names[order[last]] == names[order[first]]) {
            ++last;
        }
        // The files without a result share the empty name, and no place in the cache.
        if (names[order[first]].empty()) {
            first = last;
            continue;
        }
        for (std::size_t one = first; one < last; ++one) {
            for (std::size_t other = first; other < last; ++other) {
                if (other != one) {
                    same[order[one]].push_back(order[other]);
                }
            }
        }
        first = last;
    }
    return same;
}

} // namespace muimport::app
