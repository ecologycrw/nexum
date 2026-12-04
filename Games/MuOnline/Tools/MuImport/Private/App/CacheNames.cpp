#include "MuImport/App/CacheNames.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <numeric>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "Nexum/Core/Assert.hpp"

namespace muimport::app {

namespace {

using convert::SourceKind;

// A kind of file that the importer opens: its extension in small letters, and the folder and the ending of
// its result in the cache.
struct OpenedKind {
    SourceKind kind;
    std::string_view extension;
    std::string_view cacheFolder;
    std::string_view cacheEnding;
};

constexpr std::array<OpenedKind, 3> kOpenedKinds{{
    {.kind = SourceKind::Model, .extension = "bmd", .cacheFolder = "models/", .cacheEnding = ".nxmodel"},
    {.kind = SourceKind::JpegTexture,
     .extension = "ozj",
     .cacheFolder = "textures/",
     .cacheEnding = ".jpg.ktx2"},
    {.kind = SourceKind::TgaTexture,
     .extension = "ozt",
     .cacheFolder = "textures/",
     .cacheEnding = ".tga.ktx2"},
}};

[[nodiscard]] const OpenedKind& OpenedKindOf(SourceKind kind) noexcept {
    const auto found = std::ranges::find(kOpenedKinds, kind, &OpenedKind::kind);
    NEXUM_ASSERT(found != kOpenedKinds.end());
    return *found;
}

// The text with its ASCII letters in small letters, and every other byte as it was.
[[nodiscard]] std::string SmallAsciiLetters(std::string_view text) {
    std::string small(text);
    for (char& letter : small) {
        if (letter >= 'A' && letter <= 'Z') {
            letter = static_cast<char>(letter - 'A' + 'a');
        }
    }
    return small;
}

} // namespace

std::string ExtensionOf(std::string_view path) {
    const std::size_t slash = path.rfind('/');
    const std::string_view name = slash == std::string_view::npos ? path : path.substr(slash + 1);
    const std::size_t dot = name.rfind('.');
    if (dot == std::string_view::npos) {
        return {};
    }
    return SmallAsciiLetters(name.substr(dot + 1));
}

std::optional<SourceKind> SourceKindOf(std::string_view path) {
    const std::string extension = ExtensionOf(path);
    const auto found = std::ranges::find(kOpenedKinds, std::string_view(extension), &OpenedKind::extension);
    if (found == kOpenedKinds.end()) {
        return std::nullopt;
    }
    return found->kind;
}

std::string CacheNameOf(std::string_view source, SourceKind kind) {
    const OpenedKind& opened = OpenedKindOf(kind);
    NEXUM_ASSERT(ExtensionOf(source) == opened.extension);
    // The extension and its dot.
    const std::string_view withoutExtension = source.substr(0, source.size() - opened.extension.size() - 1);
    return std::string(opened.cacheFolder) + SmallAsciiLetters(withoutExtension) +
           std::string(opened.cacheEnding);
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
