#pragma once

// The data file of the characters and of the monsters in the repository, Games/MuOnline/Data/characters.json,
// for the tests that read it (CharactersFileTest.cpp, FigureStatesTest.cpp, FigureLoopsTest.cpp,
// ViewerCharactersFileTest.cpp and RealCacheTest.cpp): the text of a file, the data that the reader gives for
// the file, and the place of a class and of a monster in the data. The tests find the file by
// NEXUM_CHARACTERS_FILE (CMakeLists.txt).

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>

#include "Mu/Characters/CharactersData.hpp"

namespace repository_characters {

// The text of a file, as it is on the disk.
[[nodiscard]] inline std::string FileText(const char* path) {
    std::ifstream input(path, std::ios::binary);
    REQUIRE_MESSAGE(input.good(), "could not open ", path);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

// The data of the file of the repository, which the reader accepts.
[[nodiscard]] inline mu::characters::CharactersData RepositoryData() {
    const std::string text = FileText(NEXUM_CHARACTERS_FILE);
    auto data = mu::characters::ReadCharactersData(text);
    INFO("the reason: ", data ? std::string() : data.error().message);
    REQUIRE(data.has_value());
    return std::move(*data);
}

// The place of a class in the data, by its id.
[[nodiscard]] inline std::size_t ClassIndex(const mu::characters::CharactersData& data, std::string_view id) {
    for (std::size_t index = 0; index < data.classes.size(); ++index) {
        if (data.classes[index].id == id) {
            return index;
        }
    }
    FAIL("no class ", id);
    return 0;
}

// The place of a monster in the data, by its number on the server.
[[nodiscard]] inline std::size_t MonsterIndex(const mu::characters::CharactersData& data,
                                              std::uint16_t number) {
    for (std::size_t index = 0; index < data.monsters.size(); ++index) {
        if (data.monsters[index].number == number) {
            return index;
        }
    }
    FAIL("no monster ", number);
    return 0;
}

} // namespace repository_characters
