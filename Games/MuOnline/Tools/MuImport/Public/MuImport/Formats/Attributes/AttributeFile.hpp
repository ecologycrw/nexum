#pragma once

// The attribute file of the original game (World{N}/EncTerrain{M}.att), as the knowledge center describes it
// (docs/specs/formatos/atributos-de-terreno-att.md, "Visão geral", "Estrutura" and "Leitura passo a passo"):
// one attribute for each cell of a map of 256 × 256, after a header of 4 bytes, with 1 or 2 bytes per cell.
// The whole file is under the map cipher and, below it, the BUX (Formats/Crypto).
//
// The reading gives the attributes row by row from y = 0: the cell (x, y) is the attribute y × 256 + x. It
// does not say what an attribute means.

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "Nexum/Core/Result.hpp"

namespace muimport::formats {

// The columns and the rows of the grid of an attribute file, and its cells.
inline constexpr std::size_t kAttributeGridSide = 256;
inline constexpr std::size_t kAttributeCellCount = kAttributeGridSide * kAttributeGridSide;
// The bytes that an attribute file has, with 1 and with 2 bytes for each cell ("Visão geral").
inline constexpr std::size_t kOneByteAttributeFileSize = 65'540;
inline constexpr std::size_t kTwoByteAttributeFileSize = 131'076;
// Every attribute is below this number: the original game refuses a file with another one ("Estrutura").
inline constexpr std::uint8_t kFirstInvalidAttribute = 128;

// The two numbers of the path of an attribute file, World{folder}/EncTerrain{file}.att.
struct AttributeFileNumbers {
    std::uint32_t folder = 0;
    std::uint32_t file = 0;

    friend bool operator==(const AttributeFileNumbers&, const AttributeFileNumbers&) = default;
};

struct SourceAttributes {
    // 1 or 2, which the size of the file decides.
    std::uint8_t bytesPerCell = 1;
    // kAttributeCellCount attributes, each one below kFirstInvalidAttribute, row by row from y = 0: the cell
    // (x, y) is at y × kAttributeGridSide + x. With 2 bytes per cell, only the low byte of each one.
    std::vector<std::uint8_t> cells;
    // What the reading noticed but did not refuse, in this order: the cells with a high byte other than 0,
    // which is left out; a map number in the header other than the one of the folder; and a control cell with
    // another value.
    std::vector<std::string> warnings;
};

// Reads the bytes of a whole attribute file, whose path has `numbers` ("Leitura passo a passo").
// Refuses, with the reason, in this order: a size that is not one of the two, before anything else; a header
// whose version is not 0 or whose width or height, each one minus 1, is not 255; and the first cell whose low
// byte is not below kFirstInvalidAttribute.
//
// The original game also closes on a map number other than the one of the folder and, in the folders 1 to 5,
// on a control cell without its value ("Sentinelas"), which is compared whole, with its high byte. Here both
// are only warnings, as the knowledge center recommends: they say that the map was edited, and the grid is
// still good. The warning says that the original game closes only on a file that it opens: the EncTerrain{N}
// of the folder World{N}, and the four files of the states of maps with events, the 312, the 351, the 352 and
// the 401 ("Visão geral", "Quem abre cada variante"), whose map number it compares only when it loads the
// map. On any other file, the warning says that the original game never opens it.
[[nodiscard]] nexum::core::Result<SourceAttributes> ReadAttributeFile(std::span<const std::byte> file,
                                                                      const AttributeFileNumbers& numbers);

} // namespace muimport::formats
