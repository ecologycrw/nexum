// The names of the objects of the world in the panels of the map tool (CA-14 of slice 8), with nothing of
// ImGui: the name of a player, which comes from the server and may be anything (INV-12), and the one of a
// monster, by the number of its type in the data. The names that are not UTF-8 are written here byte by byte,
// from RFC 3629.
#include <doctest/doctest.h>

#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Mu/Characters/CharactersData.hpp"
#include "Mu/MapTool/ObjectNames.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/LogLine.hpp"

#include "WorldEvents.hpp"

namespace {

namespace world = mu::world;
using Characters = nexum::core::Result<mu::characters::CharactersData>;

[[nodiscard]] std::string ShownNameOf(std::string_view bytes) {
    nexum::debug::LogLine line;
    mu::maptool::AppendPlayerName(line, world_events::Name(bytes));
    return std::string(line.View());
}

[[nodiscard]] std::string ShownNameOf(const world::WorldObject& object, const Characters& characters) {
    nexum::debug::LogLine line;
    mu::maptool::AppendObjectName(line, object, characters);
    return std::string(line.View());
}

[[nodiscard]] Characters DataWithOneMonster() {
    mu::characters::CharactersData data;
    mu::characters::Monster monster;
    monster.number = 14;
    monster.name = "Monstro do teste";
    data.monsters.push_back(std::move(monster));
    return data;
}

} // namespace

TEST_CASE(
    "[0008-CA-14] the name of a player shows as it came, with ? in place of each byte that is not UTF-8 "
    "and of each control character") {
    const std::vector<std::pair<std::string_view, std::string_view>> names{
        {"test0Dk", "test0Dk"},
        {"", "sem nome"},
        // Texts that mean something to a format or to an identifier of ImGui are only texts.
        {"%s%n##a", "%s%n##a"},
        {"a b?", "a b?"},
        // Characters of 2, 3 and 4 bytes.
        {"Jo\xC3\xA3o", "Jo\xC3\xA3o"},
        {"\xED\x95\x9C", "\xED\x95\x9C"},
        {"\xF0\x9F\x98\x80", "\xF0\x9F\x98\x80"},
        // The same name in Latin-1: a first byte without the ones after it.
        {"Jo\xE3o", "Jo?o"},
        // A character that the 10 bytes of a name cut.
        {"abcdefghi\xC3\xA3", "abcdefghi?"},
        {"abcdefgh\xE2\x82\xAC", "abcdefgh??"},
        // Bytes that never start a character, and a longer form than needed.
        {"\x80"
         "a\xBF",
         "?a?"},
        {"\xC0\xAF", "??"},
        {"\xFF\xFE", "??"},
        // A half of a character of UTF-16, and a number past the last character.
        {"\xED\xA0\x80", "???"},
        {"\xF4\x90\x80\x80", "????"},
        // The control characters, which would break the line or not show.
        {"a\nb\tc\rd", "a?b?c?d"},
        {"\x01\x1F\x7F ", "??? "},
        {"\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF", "??????????"},
    };
    for (const auto& [bytes, shown] : names) {
        CAPTURE(shown);
        CHECK(ShownNameOf(bytes) == shown);
    }
}

TEST_CASE(
    "[0008-CA-14] a monster has the name that the data give to its number, and the number without one") {
    world::WorldObject monster;
    monster.kind = world::ObjectKind::NpcOrMonster;
    monster.typeNumber = 14;
    const Characters data = DataWithOneMonster();
    CHECK(ShownNameOf(monster, data) == "Monstro do teste");
    CHECK(ShownNameOf(monster, nexum::core::MakeError("no data")) == "tipo 14");
    monster.typeNumber = 257;
    CHECK(ShownNameOf(monster, data) == "tipo 257");

    // The number of the type of a player says nothing.
    world::WorldObject player;
    player.typeNumber = 14;
    player.name = world_events::Name("test1\xFF");
    CHECK(ShownNameOf(player, data) == "test1?");
}
