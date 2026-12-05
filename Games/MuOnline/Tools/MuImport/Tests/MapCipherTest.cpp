// The map cipher (CA-05 of slice 3), with the vectors of the knowledge center: the table of section 4.3 of
// docs/specs/formatos/atributos-de-terreno-att.md, made there by an implementation of its own. The second
// step of that spec is not used by the models (docs/specs/formatos/modelos-bmd.md, "Versão 0x0C").
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <vector>

#include <doctest/doctest.h>

#include "MuImport/Formats/Crypto/MapCipher.hpp"

namespace {

using muimport::formats::DecryptMapCipher;
using muimport::formats::EncryptMapCipher;

[[nodiscard]] std::vector<std::byte> Make(std::initializer_list<std::uint8_t> values) {
    std::vector<std::byte> bytes;
    for (const std::uint8_t value : values) {
        bytes.push_back(std::byte{value});
    }
    return bytes;
}

// 0, 1, 2... as many bytes as asked, going around after 255.
[[nodiscard]] std::vector<std::byte> Counting(std::size_t count) {
    std::vector<std::byte> bytes;
    for (std::size_t index = 0; index < count; ++index) {
        bytes.push_back(static_cast<std::byte>(index % 256));
    }
    return bytes;
}

TEST_CASE("[0003-CA-05] the map cipher decrypts the vector of the knowledge center") {
    std::vector<std::byte> bytes = Counting(16);
    DecryptMapCipher(bytes);
    CHECK(bytes == Make({0x73, 0x35, 0x12, 0xB6, 0x96, 0x5E, 0x8B, 0xDD, 0xF2, 0x61, 0x0D, 0xF3, 0xF3, 0x75,
                         0x9F, 0x62}));
}

TEST_CASE("[0003-CA-05] the map cipher encrypts the vector of the knowledge center") {
    std::vector<std::byte> bytes(16, std::byte{0});
    EncryptMapCipher(bytes);
    CHECK(bytes == Make({0x8F, 0xBF, 0xAE, 0x1D, 0x88, 0x5F, 0x57, 0xB3, 0xCE, 0xA4, 0xB8, 0xC4, 0x36, 0xC0,
                         0x1A, 0xF5}));
}

TEST_CASE("[0003-CA-05] the map cipher gives back what it encrypted, past the 16 bytes of its fixed key") {
    const std::vector<std::byte> plain = Counting(600);
    std::vector<std::byte> bytes = plain;
    EncryptMapCipher(bytes);
    CHECK(bytes != plain);
    DecryptMapCipher(bytes);
    CHECK(bytes == plain);
}

TEST_CASE("the map cipher keeps the size and accepts no bytes at all") {
    std::vector<std::byte> bytes;
    EncryptMapCipher(bytes);
    DecryptMapCipher(bytes);
    CHECK(bytes.empty());
}

} // namespace
