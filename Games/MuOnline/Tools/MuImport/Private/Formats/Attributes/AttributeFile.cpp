// The attribute file of the original game, as the knowledge center describes it
// (docs/specs/formatos/atributos-de-terreno-att.md, "Visão geral", "Estrutura", "Leitura passo a passo",
// "Sentinelas" and sections 4.1 and 4.2, and the finding
// knowledge/formatos/2026-11-22-arquivo-encterrain-att.md): the size decides the bytes of each cell, the map
// cipher comes off first and the BUX after it, and only the low byte of a cell is its attribute.

#include "MuImport/Formats/Attributes/AttributeFile.hpp"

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
#include "MuImport/Formats/Crypto/Bux.hpp"
#include "MuImport/Formats/Crypto/MapCipher.hpp"
#include "MuImport/Text/MessageText.hpp"

namespace muimport::formats {

namespace {

using nexum::core::MakeError;
using nexum::core::Result;

// The header ("Estrutura"): the version, the map number, the width minus 1 and the height minus 1, a byte
// each. The cells follow it.
constexpr std::size_t kVersionAt = 0;
constexpr std::size_t kMapNumberAt = 1;
constexpr std::size_t kWidthAt = 2;
constexpr std::size_t kHeightAt = 3;
constexpr std::size_t kCellsStart = 4;
constexpr std::uint8_t kVersion = 0;
constexpr std::uint8_t kLastColumnOrRow = 255;
static_assert(kCellsStart + kAttributeCellCount == kOneByteAttributeFileSize);
static_assert(kCellsStart + (2 * kAttributeCellCount) == kTwoByteAttributeFileSize);

// A cell whose value the original game checks in the map of one folder ("Sentinelas").
struct ControlCell {
    std::uint32_t folderNumber = 0;
    std::size_t x = 0;
    std::size_t y = 0;
    std::uint16_t value = 0;
};
constexpr std::array kControlCells{
    ControlCell{.folderNumber = 1, .x = 135, .y = 123, .value = 5},
    ControlCell{.folderNumber = 2, .x = 227, .y = 120, .value = 4},
    ControlCell{.folderNumber = 3, .x = 208, .y = 55, .value = 5},
    ControlCell{.folderNumber = 4, .x = 186, .y = 119, .value = 5},
    ControlCell{.folderNumber = 5, .x = 193, .y = 75, .value = 5},
};

// The attribute files that the original game opens besides the EncTerrain{N} of each folder World{N}, one for
// each state of a map with an event ("Visão geral", "Quem abre cada variante").
constexpr std::array kStateFiles{
    AttributeFileNumbers{.folder = 31, .file = 312},
    AttributeFileNumbers{.folder = 35, .file = 351},
    AttributeFileNumbers{.folder = 35, .file = 352},
    AttributeFileNumbers{.folder = 40, .file = 401},
};

[[nodiscard]] std::string CellName(std::size_t x, std::size_t y) {
    return "(" + std::to_string(x) + ", " + std::to_string(y) + ")";
}

[[nodiscard]] Result<void> CheckHeaderByte(std::span<const std::byte> plain, std::size_t at,
                                           std::string_view name, std::uint8_t expected) {
    const std::uint8_t value = ByteAt(plain, at);
    if (value == expected) {
        return {};
    }
    return MakeError("byte " + std::to_string(at) + " of the header, " + std::string(name) + ", is " +
                     std::to_string(value) + ", and an attribute file has " + std::to_string(expected));
}

[[nodiscard]] Result<void> CheckHeader(std::span<const std::byte> plain) {
    if (auto version = CheckHeaderByte(plain, kVersionAt, "the version", kVersion); !version) {
        return version;
    }
    if (auto width = CheckHeaderByte(plain, kWidthAt, "the width minus 1", kLastColumnOrRow); !width) {
        return width;
    }
    return CheckHeaderByte(plain, kHeightAt, "the height minus 1", kLastColumnOrRow);
}

// The whole value of each cell, in little-endian when it has 2 bytes.
[[nodiscard]] std::vector<std::uint16_t> CellValues(std::span<const std::byte> cells,
                                                    std::size_t bytesPerCell) {
    std::vector<std::uint16_t> values;
    values.reserve(kAttributeCellCount);
    for (std::size_t at = 0; at < cells.size(); at += bytesPerCell) {
        values.push_back(bytesPerCell == 2 ? IntegerAt<std::uint16_t>(cells, at) : ByteAt(cells, at));
    }
    return values;
}

// The low byte of each value, which is the attribute.
[[nodiscard]] Result<std::vector<std::uint8_t>> AttributesOf(std::span<const std::uint16_t> values) {
    std::vector<std::uint8_t> attributes;
    attributes.reserve(values.size());
    for (const std::uint16_t value : values) {
        const auto attribute = static_cast<std::uint8_t>(value & 0xFFU);
        if (attribute >= kFirstInvalidAttribute) {
            const std::size_t cell = attributes.size();
            return MakeError("the cell " + CellName(cell % kAttributeGridSide, cell / kAttributeGridSide) +
                             " has the attribute " + std::to_string(attribute) +
                             ", and every attribute is below " + std::to_string(kFirstInvalidAttribute));
        }
        attributes.push_back(attribute);
    }
    return attributes;
}

[[nodiscard]] std::optional<std::string> HighByteWarning(std::span<const std::uint16_t> values) {
    const auto count = std::ranges::count_if(values, [](std::uint16_t value) { return value > 0xFFU; });
    if (count == 0) {
        return std::nullopt;
    }
    return Counted(static_cast<std::uint64_t>(count), "cell has", "cells have") +
           " a high byte other than 0, which the reading leaves out, as the original game does";
}

// What the original game does with a file whose map number or control cell is not the one it asks for.
[[nodiscard]] std::string OriginalGameText(const AttributeFileNumbers& numbers) {
    if (numbers.file == numbers.folder || std::ranges::find(kStateFiles, numbers) != kStateFiles.end()) {
        return "the original game closes on this file";
    }
    return "the original game never opens this file";
}

[[nodiscard]] std::optional<std::string> MapNumberWarning(std::uint8_t mapNumber,
                                                          const AttributeFileNumbers& numbers) {
    if (mapNumber == numbers.folder) {
        return std::nullopt;
    }
    return "the header gives the map number " + std::to_string(mapNumber) + ", and the folder gives " +
           std::to_string(numbers.folder) + ": " + OriginalGameText(numbers);
}

// The warning of the control cell of the folder, if it has one, with another value. The value is the whole
// one, with the high byte, as the original game compares it.
[[nodiscard]] std::optional<std::string> ControlCellWarning(std::span<const std::uint16_t> values,
                                                            const AttributeFileNumbers& numbers) {
    for (const ControlCell& control : kControlCells) {
        const std::uint16_t value = values[(control.y * kAttributeGridSide) + control.x];
        if (control.folderNumber == numbers.folder && value != control.value) {
            return "the control cell " + CellName(control.x, control.y) + " has the value " +
                   std::to_string(value) + ", and the folder " + std::to_string(numbers.folder) +
                   " asks for " + std::to_string(control.value) + ": " + OriginalGameText(numbers);
        }
    }
    return std::nullopt;
}

} // namespace

Result<SourceAttributes> ReadAttributeFile(std::span<const std::byte> file,
                                           const AttributeFileNumbers& numbers) {
    if (file.size() != kOneByteAttributeFileSize && file.size() != kTwoByteAttributeFileSize) {
        return MakeError("the file has " + BytesText(file.size()) + ", and an attribute file has " +
                         std::to_string(kOneByteAttributeFileSize) + ", with 1 for each cell, or " +
                         std::to_string(kTwoByteAttributeFileSize) + ", with 2");
    }
    std::vector<std::byte> plain(file.begin(), file.end());
    DecryptMapCipher(plain);
    ApplyBuxContinuous(plain);
    if (auto header = CheckHeader(plain); !header) {
        return tl::unexpected(header.error());
    }

    SourceAttributes read;
    read.bytesPerCell = file.size() == kTwoByteAttributeFileSize ? 2 : 1;
    const std::vector<std::uint16_t> values =
        CellValues(std::span<const std::byte>(plain).subspan(kCellsStart), read.bytesPerCell);
    auto attributes = AttributesOf(values);
    if (!attributes) {
        return tl::unexpected(attributes.error());
    }
    read.cells = std::move(*attributes);

    for (std::optional<std::string>& warning :
         std::array{HighByteWarning(values), MapNumberWarning(ByteAt(plain, kMapNumberAt), numbers),
                    ControlCellWarning(values, numbers)}) {
        if (warning) {
            read.warnings.push_back(std::move(*warning));
        }
    }
    return read;
}

} // namespace muimport::formats
