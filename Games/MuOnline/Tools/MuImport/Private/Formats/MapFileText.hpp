#pragma once

// What the messages of the readings of the files of a map, its attributes and its ground, write the same way:
// a cell of the map, and a map number in the header that is not the one of the folder.

#include <cstddef>
#include <cstdint>
#include <string>

namespace muimport::formats {

// "(x, y)".
[[nodiscard]] inline std::string CellText(std::size_t x, std::size_t y) {
    return "(" + std::to_string(x) + ", " + std::to_string(y) + ")";
}

// "the header gives the map number 2, and the folder gives 1".
[[nodiscard]] inline std::string OtherMapNumberText(std::uint8_t mapNumber, std::uint32_t folderNumber) {
    return "the header gives the map number " + std::to_string(mapNumber) + ", and the folder gives " +
           std::to_string(folderNumber);
}

} // namespace muimport::formats
