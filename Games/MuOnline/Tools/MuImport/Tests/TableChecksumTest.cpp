// The checksum of the data tables (CA-07 of slice 7), with the vectors of the knowledge center: the table
// "Vetores (implementação própria)" of docs/specs/formatos/tabelas-de-dados.md, made there by an
// implementation of its own and made again, for the plan of slice 7, by another one from the description
// alone, which also gave the checksum of no byte and of the bytes FF.
#include <cstddef>
#include <cstdint>
#include <vector>

#include <doctest/doctest.h>

#include "MuImport/Formats/Table/TableChecksum.hpp"

namespace {

using muimport::formats::TableChecksum;

// 0, 1, 2... as many bytes as asked, going around after 255.
[[nodiscard]] std::vector<std::byte> Counting(std::size_t count) {
    std::vector<std::byte> bytes;
    for (std::size_t index = 0; index < count; ++index) {
        bytes.push_back(static_cast<std::byte>(index % 256));
    }
    return bytes;
}

TEST_CASE("[0007-CA-07] the checksum of the bytes 00 to 1F with the key 0x2BC1 is the one of the knowledge "
          "center") {
    CHECK(TableChecksum(Counting(32), 0x2BC1) == 0x5FBB77C1U);
}

TEST_CASE("[0007-CA-07] the checksum of the bytes 00 to 1F with the key 0x5A18 is the one of the knowledge "
          "center") {
    CHECK(TableChecksum(Counting(32), 0x5A18) == 0x21ABEBAAU);
}

TEST_CASE("[0007-CA-07] the checksum leaves out the bytes after the last whole word") {
    std::vector<std::byte> bytes = Counting(32);
    bytes.push_back(std::byte{0xFF});
    CHECK(TableChecksum(bytes, 0x2BC1) == 0x5FBB77C1U);
    bytes.push_back(std::byte{0xFF});
    bytes.push_back(std::byte{0xFF});
    CHECK(TableChecksum(bytes, 0x2BC1) == 0x5FBB77C1U);
}

TEST_CASE("[0007-CA-07] the checksum of no byte is the key times 512") {
    CHECK(TableChecksum({}, 0x7F1D) == 0x00FE3A00U);

    // Fewer than 4 bytes make no word either.
    const std::vector<std::byte> three = Counting(3);
    CHECK(TableChecksum(three, 0x7F1D) == 0x00FE3A00U);
}

TEST_CASE("[0007-CA-07] the checksum keeps only the 32 lowest bits of each sum") {
    // The bytes 00 to 1F never pass 32 bits, and these do: without dropping the bits above them until the
    // end, the checksum would be 0x9C7FB309.
    const std::vector<std::byte> bytes(32, std::byte{0xFF});
    CHECK(TableChecksum(bytes, 0x2BC1) == 0x007FB309U);
}

} // namespace
