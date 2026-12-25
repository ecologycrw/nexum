// What the attributes of the cells of a MU map mean and the two rules of walking, the client's and the
// server's, over the grid of the kit (CA-10 of slice 8). The values and the answers are the ones of the table
// of the plan of slice 8 ("As duas regras de andar"), written out here from the description of the knowledge
// center and not taken from the rules.
#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "Mu/World/MapAttributes.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"

namespace {

using mu::world::kClientWalkRule;
using mu::world::kServerWalkRule;
using nexum::gridrpg::AttributeGrid;

struct Answer {
    std::uint8_t value;
    bool client;
    bool server;
};

constexpr std::array<Answer, 14> kAnswers{{
    {.value = 0, .client = true, .server = true},
    {.value = 1, .client = true, .server = true},
    // The mark of a character that the file has is cleared by the client.
    {.value = 2, .client = true, .server = false},
    {.value = 3, .client = true, .server = false},
    {.value = 4, .client = false, .server = false},
    {.value = 5, .client = false, .server = false},
    {.value = 8, .client = false, .server = false},
    {.value = 16, .client = false, .server = false},
    // The action and the special height, alone, with the safe zone and together.
    {.value = 32, .client = true, .server = false},
    {.value = 33, .client = true, .server = false},
    {.value = 64, .client = true, .server = false},
    {.value = 65, .client = true, .server = false},
    {.value = 96, .client = true, .server = false},
    // The special height does not open a cell without passage.
    {.value = 68, .client = false, .server = false},
}};

// A map of a single row, with the values of the table in their order.
[[nodiscard]] AttributeGrid TableGrid() {
    std::vector<std::uint8_t> values;
    for (const Answer& answer : kAnswers) {
        values.push_back(answer.value);
    }
    const auto columns = static_cast<std::uint16_t>(values.size());
    auto grid = AttributeGrid::FromValues(columns, 1, std::move(values));
    REQUIRE(grid.has_value());
    return *std::move(grid);
}

} // namespace

TEST_CASE("[0008-CA-10] each attribute of a map is the bit that the knowledge center gives it") {
    CHECK(mu::world::kSafeZone == 0x01);
    CHECK(mu::world::kCharacterMark == 0x02);
    CHECK(mu::world::kNoPassage == 0x04);
    CHECK(mu::world::kNoGround == 0x08);
    CHECK(mu::world::kWater == 0x10);
    CHECK(mu::world::kAction == 0x20);
    CHECK(mu::world::kSpecialHeight == 0x40);
    CHECK(mu::world::kHighCamera == 0x80);
}

TEST_CASE("[0008-CA-10] the client and the server let each value of the table of the plan be walked on, or "
          "not") {
    const AttributeGrid grid = TableGrid();
    for (std::size_t at = 0; at < kAnswers.size(); ++at) {
        const Answer& answer = kAnswers.at(at);
        CAPTURE(static_cast<int>(answer.value));
        const nexum::gridrpg::GridCell cell{.x = static_cast<std::int32_t>(at), .y = 0};
        CHECK(grid.IsWalkable(cell, kClientWalkRule) == answer.client);
        CHECK(grid.IsWalkable(cell, kServerWalkRule) == answer.server);
    }
    // 0, 1, 2, 3, 32, 33, 64, 65 and 96; and 0 and 1.
    CHECK(grid.CountWalkable(kClientWalkRule) == 9);
    CHECK(grid.CountWalkable(kServerWalkRule) == 2);
}

TEST_CASE("[0008-CA-13] only the client walks where it lets a value of the table be walked on and the server "
          "does not") {
    int onlyTheClient = 0;
    for (const Answer& answer : kAnswers) {
        CAPTURE(static_cast<int>(answer.value));
        CHECK(mu::world::OnlyClientWalks(answer.value) == (answer.client && !answer.server));
        onlyTheClient += mu::world::OnlyClientWalks(answer.value) ? 1 : 0;
    }
    // 2, 3, 32, 33, 64, 65 and 96.
    CHECK(onlyTheClient == 7);
}

TEST_CASE("[0008-CA-10] the client lets through every value that the server does, and more") {
    int onlyTheClient = 0;
    for (int value = 0; value < 256; ++value) {
        CAPTURE(value);
        const auto attribute = static_cast<std::uint8_t>(value);
        const bool client = kClientWalkRule.Allows(attribute);
        // By the description: the bits 0x02, 0x20, 0x40 and 0x80 are nothing to the client, and any other but
        // the safe zone blocks it; and the server takes only the values 0 and 1.
        CHECK(client == ((value & 0x1C) == 0));
        CHECK(kServerWalkRule.Allows(attribute) == (value <= 1));
        if (kServerWalkRule.Allows(attribute)) {
            CHECK(client);
        } else if (client) {
            ++onlyTheClient;
        }
    }
    // The 5 bits that do not block the client give it 32 values, and the server takes 2 of them.
    CHECK(onlyTheClient == 30);
}
