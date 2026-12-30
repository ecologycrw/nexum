// The ground file of the original game, as the knowledge center describes it
// (docs/specs/formatos/chao-do-mapa-map.md, "Visão geral" and section 1, and the finding
// knowledge/formatos/2026-12-27-chao-de-lorencia-map-e-desenho.md, "Arquivo"): the map cipher comes off the
// whole file, and the header and three layers of one byte per cell are below it.

#include "MuImport/Formats/Ground/GroundFile.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "../ByteAt.hpp"
#include "../MapFileText.hpp"
#include "MuImport/Formats/Crypto/MapCipher.hpp"
#include "MuImport/Text/MessageText.hpp"

namespace muimport::formats {

namespace {

using nexum::core::MakeError;
using nexum::core::Result;

// The header (section 1): the version and the map number, a byte each. The three layers follow it.
constexpr std::size_t kVersionAt = 0;
constexpr std::size_t kMapNumberAt = 1;
constexpr std::size_t kLowerStart = 2;
constexpr std::size_t kUpperStart = 65'538;
constexpr std::size_t kBlendStart = 131'074;
constexpr std::uint8_t kVersion = 0;
static_assert(kLowerStart + kGroundCellCount == kUpperStart);
static_assert(kUpperStart + kGroundCellCount == kBlendStart);
static_assert(kBlendStart + kGroundCellCount == kGroundFileSize);

// The layer whose first cell is at `start`.
[[nodiscard]] std::vector<std::uint8_t> LayerAt(std::span<const std::byte> plain, std::size_t start) {
    std::vector<std::uint8_t> layer(kGroundCellCount);
    std::ranges::transform(plain.subspan(start, kGroundCellCount), layer.begin(),
                           [](std::byte value) { return std::to_integer<std::uint8_t>(value); });
    return layer;
}

[[nodiscard]] std::optional<std::string> VersionWarning(std::uint8_t version) {
    if (version == kVersion) {
        return std::nullopt;
    }
    return "byte " + std::to_string(kVersionAt) + " of the header, the version, is " +
           std::to_string(version) + ", and a ground file has " + std::to_string(kVersion) +
           ": the original game ignores it";
}

[[nodiscard]] bool IsTexture(std::uint8_t number) noexcept {
    return number <= kLastGroundTexture;
}

[[nodiscard]] bool IsTextureOrNone(std::uint8_t number) noexcept {
    return IsTexture(number) || number == kNoUpperGroundTexture;
}

// The warning of the cells of a layer whose number is none of the ones that `isGood` takes, which `good` says
// in words: how many they are, and the first of them in the order of the file.
[[nodiscard]] std::optional<std::string> TextureWarning(std::span<const std::uint8_t> layer,
                                                        std::string_view name, std::string_view good,
                                                        bool (*isGood)(std::uint8_t)) {
    const auto first = std::ranges::find_if_not(layer, isGood);
    if (first == layer.end()) {
        return std::nullopt;
    }
    const auto count =
        std::ranges::count_if(layer, [isGood](std::uint8_t number) { return !isGood(number); });
    const auto cell = static_cast<std::size_t>(first - layer.begin());
    return "the " + std::string(name) + " layer has " +
           Counted(static_cast<std::uint64_t>(count), "cell", "cells") + " with a number that is not " +
           std::string(good) + ": the first is " + CellText(cell % kGroundGridSide, cell / kGroundGridSide) +
           ", with " + std::to_string(*first);
}

} // namespace

Result<SourceGround> ReadGroundFile(std::span<const std::byte> file, std::uint32_t folderNumber) {
    if (file.size() != kGroundFileSize) {
        return MakeError("the file has " + BytesText(file.size()) + ", and a ground file has " +
                         std::to_string(kGroundFileSize));
    }
    std::vector<std::byte> plain(file.begin(), file.end());
    DecryptMapCipher(plain);
    const std::uint8_t mapNumber = ByteAt(plain, kMapNumberAt);
    if (mapNumber != folderNumber) {
        return MakeError(OtherMapNumberText(mapNumber, folderNumber) +
                         ": the original game closes on this file");
    }

    SourceGround read{.lower = LayerAt(plain, kLowerStart),
                      .upper = LayerAt(plain, kUpperStart),
                      .blend = LayerAt(plain, kBlendStart),
                      .warnings = {}};
    const std::string texture = "a texture (0 to " + std::to_string(kLastGroundTexture) + ")";
    const std::string none = " or none (" + std::to_string(kNoUpperGroundTexture) + ")";
    for (std::optional<std::string>& warning :
         std::array{VersionWarning(ByteAt(plain, kVersionAt)),
                    TextureWarning(read.lower, "lower", texture, IsTexture),
                    TextureWarning(read.upper, "upper", texture + none, IsTextureOrNone)}) {
        if (warning) {
            read.warnings.push_back(std::move(*warning));
        }
    }
    return read;
}

} // namespace muimport::formats
