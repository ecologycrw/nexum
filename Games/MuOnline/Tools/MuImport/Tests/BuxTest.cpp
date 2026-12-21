// The BUX of the data tables (CA-07 of slice 7), with the vectors of the knowledge center: the table "Vetores
// (implementação própria)" of docs/specs/formatos/tabelas-de-dados.md, made there by an implementation of its
// own and made again, for the plan of slice 7, by another one from the description alone.
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <vector>

#include <doctest/doctest.h>

#include "MuImport/Formats/Table/Bux.hpp"

namespace {

using muimport::formats::ApplyBuxContinuous;
using muimport::formats::ApplyBuxPerRecord;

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

TEST_CASE("[0007-CA-07] the continuous BUX gives the vector of the knowledge center") {
    std::vector<std::byte> bytes = Make({0x00, 0x01, 0x02, 0x03, 0x04});
    ApplyBuxContinuous(bytes);
    CHECK(bytes == Make({0xFC, 0xCE, 0xA9, 0xFF, 0xCB}));
}

TEST_CASE("[0007-CA-07] the BUX of two records gives the vector of the knowledge center") {
    // The records 00 01 02 03 and 04: the second one starts the key again.
    std::vector<std::byte> bytes = Make({0x00, 0x01, 0x02, 0x03, 0x04});
    ApplyBuxPerRecord(bytes, 4);
    CHECK(bytes == Make({0xFC, 0xCE, 0xA9, 0xFF, 0xF8}));

    std::vector<std::byte> first = Make({0x00, 0x01, 0x02, 0x03});
    std::vector<std::byte> second = Make({0x04});
    ApplyBuxContinuous(first);
    ApplyBuxContinuous(second);
    CHECK(first == Make({0xFC, 0xCE, 0xA9, 0xFF}));
    CHECK(second == Make({0xF8}));
}

// The two next cases serve CA-07: they check what the spec of the knowledge center says of the two ways.
TEST_CASE("the BUX per record and the continuous one agree only for records of a multiple of 3") {
    const std::vector<std::byte> plain = Counting(36);
    std::vector<std::byte> continuous = plain;
    ApplyBuxContinuous(continuous);

    for (const std::size_t recordSize : {std::size_t{3}, std::size_t{6}, std::size_t{12}, std::size_t{36}}) {
        CAPTURE(recordSize);
        std::vector<std::byte> perRecord = plain;
        ApplyBuxPerRecord(perRecord, recordSize);
        CHECK(perRecord == continuous);
    }
    for (const std::size_t recordSize : {std::size_t{1}, std::size_t{2}, std::size_t{4}, std::size_t{5}}) {
        CAPTURE(recordSize);
        std::vector<std::byte> perRecord = plain;
        ApplyBuxPerRecord(perRecord, recordSize);
        CHECK(perRecord != continuous);
    }
}

TEST_CASE("the BUX gives back what it encrypted, in both ways") {
    const std::vector<std::byte> plain = Counting(600);

    std::vector<std::byte> continuous = plain;
    ApplyBuxContinuous(continuous);
    CHECK(continuous != plain);
    ApplyBuxContinuous(continuous);
    CHECK(continuous == plain);

    std::vector<std::byte> perRecord = plain;
    ApplyBuxPerRecord(perRecord, 88);
    CHECK(perRecord != plain);
    ApplyBuxPerRecord(perRecord, 88);
    CHECK(perRecord == plain);
}

TEST_CASE("the BUX keeps the size and accepts no bytes at all") {
    std::vector<std::byte> bytes;
    ApplyBuxContinuous(bytes);
    ApplyBuxPerRecord(bytes, 14);
    CHECK(bytes.empty());

    // Only the bytes of the span change.
    std::vector<std::byte> around = Make({0x00, 0x00, 0x00, 0x00});
    ApplyBuxContinuous(std::span<std::byte>(around).subspan(1, 2));
    CHECK(around == Make({0x00, 0xFC, 0xCF, 0x00}));
}

} // namespace
