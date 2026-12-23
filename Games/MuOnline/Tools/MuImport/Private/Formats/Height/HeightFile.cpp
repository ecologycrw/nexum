// The height file of the original game, as the knowledge center describes it
// (docs/specs/formatos/heightmap-ozb.md, "Visão geral", "Estrutura" and "Leitura passo a passo", and the
// finding knowledge/formatos/2026-12-01-heightmap-ozb.md, "Quem escolhe o modo" and "Pasta de cada mapa"):
// the mode comes from the folder, the size of the mode is checked first, and the header is ignored.

#include "MuImport/Formats/Height/HeightFile.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "Nexum/Core/Assert.hpp"
#include "Nexum/Core/ByteReader.hpp"

namespace muimport::formats {

namespace {

using nexum::core::ByteReader;
using nexum::core::MakeError;
using nexum::core::Result;

// The first byte of the heights in each kind of file ("Estrutura"): after the prefix of 4 bytes and the 1,080
// bytes of the header, or after the prefix and the two headers of a BMP, of 14 and 40 bytes.
constexpr std::size_t kEightBitHeightsStart = 1084;
constexpr std::size_t kTwentyFourBitHeightsStart = 58;
constexpr std::size_t kTwentyFourBitCellSize = 3;
static_assert(kEightBitHeightsStart + kHeightCellCount == kEightBitHeightFileSize);
static_assert(kTwentyFourBitHeightsStart + (kTwentyFourBitCellSize * kHeightCellCount) ==
              kTwentyFourBitHeightFileSize);

constexpr std::uint8_t kEightBits = 8;
constexpr std::uint8_t kTwentyFourBits = 24;

// What a byte of a file of 8 bits is multiplied by, and what the value of a file of 24 bits loses
// ("Visão geral").
constexpr double kUsualFactor = 1.5;
constexpr double kTimesThreeFactor = 3.0;
constexpr double kTwentyFourBitOffset = 500.0;

// The folders of the height files: "World" and the number N of the folder. The numbers whose mode is not the
// usual one: the folders of the maps 42, 63 and 66, and the one of the map 55 ("Visão geral").
constexpr std::string_view kFolderStart = "world";
constexpr std::array<std::string_view, 3> kTwentyFourBitFolderNumbers{"43", "64", "67"};
constexpr std::string_view kTimesThreeFolderNumber = "56";

// The fields of the header that give a warning, in the whole file (the public format of the BMP): the
// signature "BM" of a BMP, after the prefix of 4 bytes, and its bits per pixel, 14 bytes into the header of
// its image, which follows the header of 14 bytes of the file.
constexpr std::size_t kBmpSignatureAt = 4;
constexpr std::size_t kBmpBitsPerPixelAt = 32;

[[nodiscard]] char SmallAsciiLetter(char letter) noexcept {
    return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter;
}

[[nodiscard]] bool IsDigit(char letter) noexcept {
    return letter >= '0' && letter <= '9';
}

// The number N of a folder World{N}, as the game writes a number, or nothing for another folder.
[[nodiscard]] std::optional<std::string_view> FolderNumber(std::string_view folder) noexcept {
    if (folder.size() <= kFolderStart.size()) {
        return std::nullopt;
    }
    for (std::size_t at = 0; at < kFolderStart.size(); ++at) {
        if (SmallAsciiLetter(folder[at]) != kFolderStart[at]) {
            return std::nullopt;
        }
    }
    const std::string_view number = folder.substr(kFolderStart.size());
    if (number.front() == '0' || !std::ranges::all_of(number, IsDigit)) {
        return std::nullopt;
    }
    return number;
}

[[nodiscard]] std::size_t FileSizeOf(HeightMode mode) noexcept {
    return mode == HeightMode::TwentyFourBits ? kTwentyFourBitHeightFileSize : kEightBitHeightFileSize;
}

[[nodiscard]] std::uint8_t ByteAt(std::span<const std::byte> bytes, std::size_t offset) noexcept {
    return std::to_integer<std::uint8_t>(bytes[offset]);
}

[[nodiscard]] std::string BytesText(std::size_t count) {
    return std::to_string(count) + (count == 1 ? " byte" : " bytes");
}

// The size of the mode is checked before anything else, also in the mode of 24 bits, whose size the original
// game does not check ("Leitura passo a passo").
[[nodiscard]] Result<void> CheckSize(std::size_t size, HeightMode mode) {
    if (size >= FileSizeOf(mode)) {
        return {};
    }
    if (mode == HeightMode::TwentyFourBits) {
        return MakeError(
            "the file has " + BytesText(size) + ", and a height file of 24 bits needs at least " +
            std::to_string(kTwentyFourBitHeightFileSize) + ": " + std::to_string(kTwentyFourBitHeightsStart) +
            " before the heights and " + std::to_string(kTwentyFourBitCellSize) + " for each of the " +
            std::to_string(kHeightCellCount) +
            " cells (the original game does not check this size, and reads past the end of the file)");
    }
    return MakeError("the file has " + BytesText(size) + ", and a height file of 8 bits needs at least " +
                     std::to_string(kEightBitHeightFileSize) + ": " + std::to_string(kEightBitHeightsStart) +
                     " before the heights and 1 for each of the " + std::to_string(kHeightCellCount) +
                     " cells");
}

// One byte per cell, times the factor of the mode. The product is exact in a float: at most 255 × 3.0, in
// halves.
[[nodiscard]] std::vector<float> EightBitHeights(std::span<const std::byte> cells, double factor) {
    std::vector<float> heights;
    heights.reserve(cells.size());
    for (const std::byte cell : cells) {
        heights.push_back(static_cast<float>(std::to_integer<std::uint8_t>(cell) * factor));
    }
    return heights;
}

// Three bytes per cell, the highest first, minus 500. The value is exact in a float: it has at most 24 bits.
[[nodiscard]] std::vector<float> TwentyFourBitHeights(std::span<const std::byte> cells) {
    std::vector<float> heights;
    heights.reserve(cells.size() / kTwentyFourBitCellSize);
    for (std::size_t at = 0; at < cells.size(); at += kTwentyFourBitCellSize) {
        const std::uint32_t value = (std::uint32_t{ByteAt(cells, at)} << 16U) |
                                    (std::uint32_t{ByteAt(cells, at + 1)} << 8U) | ByteAt(cells, at + 2);
        heights.push_back(static_cast<float>(static_cast<double>(value) - kTwentyFourBitOffset));
    }
    return heights;
}

// The warning of a header that is not the one of a BMP of the bits of the mode. The file has the size of its
// mode, so both fields are in it.
[[nodiscard]] std::optional<std::string> HeaderWarning(std::span<const std::byte> file, HeightMode mode) {
    if (ByteAt(file, kBmpSignatureAt) != 'B' || ByteAt(file, kBmpSignatureAt + 1) != 'M') {
        return "the header is not the one of a BMP: the bytes " + std::to_string(kBmpSignatureAt) + " and " +
               std::to_string(kBmpSignatureAt + 1) +
               " are not \"BM\", and the folder alone decides how the file is read";
    }
    const auto bitsPerPixel = static_cast<std::uint16_t>(ByteAt(file, kBmpBitsPerPixelAt) |
                                                         (ByteAt(file, kBmpBitsPerPixelAt + 1) << 8U));
    const std::uint8_t modeBits = HeightBitsOf(mode);
    if (bitsPerPixel != modeBits) {
        return "the header of the BMP says " + std::to_string(bitsPerPixel) +
               " bits per pixel, and the folder reads the file with " + std::to_string(modeBits) +
               ": the header is ignored";
    }
    return std::nullopt;
}

// The shortest text that gives the height back.
[[nodiscard]] std::string HeightText(float height) {
    std::array<char, 32> digits{};
    const auto written = std::to_chars(digits.data(), digits.data() + digits.size(), height);
    NEXUM_ASSERT(written.ec == std::errc{});
    return {digits.data(), written.ptr};
}

[[nodiscard]] std::optional<std::string> SingleHeightWarning(const std::vector<float>& heights) {
    const float first = heights.front();
    if (!std::ranges::all_of(heights, [first](float height) { return height == first; })) {
        return std::nullopt;
    }
    return "every one of the " + std::to_string(heights.size()) + " cells has the height " +
           HeightText(first);
}

} // namespace

std::optional<HeightMode> HeightModeOfFolder(std::string_view folder) {
    const std::optional<std::string_view> number = FolderNumber(folder);
    if (!number) {
        return std::nullopt;
    }
    if (std::ranges::find(kTwentyFourBitFolderNumbers, *number) != kTwentyFourBitFolderNumbers.end()) {
        return HeightMode::TwentyFourBits;
    }
    if (*number == kTimesThreeFolderNumber) {
        return HeightMode::EightBitsTimesThree;
    }
    return HeightMode::EightBits;
}

std::uint8_t HeightBitsOf(HeightMode mode) noexcept {
    return mode == HeightMode::TwentyFourBits ? kTwentyFourBits : kEightBits;
}

Result<SourceHeights> ReadHeightFile(std::span<const std::byte> file, HeightMode mode) {
    if (auto size = CheckSize(file.size(), mode); !size) {
        return tl::unexpected(size.error());
    }
    const bool twentyFourBits = mode == HeightMode::TwentyFourBits;
    ByteReader reader(file);
    if (auto header =
            reader.Skip(twentyFourBits ? kTwentyFourBitHeightsStart : kEightBitHeightsStart, "the header");
        !header) {
        return tl::unexpected(header.error());
    }
    auto cells =
        reader.ReadBytes(kHeightCellCount * (twentyFourBits ? kTwentyFourBitCellSize : 1), "the heights");
    if (!cells) {
        return tl::unexpected(cells.error());
    }

    SourceHeights read;
    read.mode = mode;
    if (twentyFourBits) {
        read.heights = TwentyFourBitHeights(*cells);
    } else {
        read.heights = EightBitHeights(*cells, mode == HeightMode::EightBitsTimesThree ? kTimesThreeFactor
                                                                                       : kUsualFactor);
    }
    if (!reader.AtEnd()) {
        read.warnings.push_back("the file has " + BytesText(reader.Remaining()) +
                                " after the heights, from byte " + std::to_string(reader.Offset()) +
                                ", which the reading ignores");
    }
    if (std::optional<std::string> header = HeaderWarning(file, mode)) {
        read.warnings.push_back(std::move(*header));
    }
    if (std::optional<std::string> single = SingleHeightWarning(read.heights)) {
        read.warnings.push_back(std::move(*single));
    }
    return read;
}

} // namespace muimport::formats
