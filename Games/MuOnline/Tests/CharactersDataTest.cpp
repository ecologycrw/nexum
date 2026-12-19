// The reader of the data of the characters and of the monsters (CA-04 of slice 6; the plan, "O arquivo de
// dados"): a text of its own, with every part of the format, read field by field, and each refusal of the
// plan with the path of the field and the exact reason. The names and the numbers of these texts are made up:
// the numbers of the knowledge center enter only the file of the repository (T10 and T11).
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include <doctest/doctest.h>

#include "Mu/Characters/CharactersData.hpp"
#include "Nexum/Animation/FrameAdvance.hpp"

using mu::characters::CharactersData;
using mu::characters::MonsterBody;
using mu::characters::MonsterModelIndex;
using mu::characters::ReadCharactersData;
using mu::characters::SpeedBonus;
using nexum::animation::ClipEnd;

namespace {

// Every part of the format: 8 actions of the player, two classes (the second with its states in another order
// and two forms), two monster models, and four monsters, each with its map and its level, one of them with
// the body of a character. Each speed is a sum of powers of 2, which a float keeps exactly.
constexpr std::string_view kText = R"({
  "format": 1,
  "player": { "model": "body/frame", "textures": "body" },
  "playerActions": [
    { "action": 5, "speed": 0.25, "end": "repeat", "bonus": "none", "source": "own notes, idle" },
    { "action": 6, "speed": 0.5, "end": "repeat", "bonus": "none", "source": "own notes, walk" },
    { "action": 7, "speed": 0.75, "end": "repeat", "bonus": "none", "source": "own notes, run" },
    { "action": 8, "speed": 1.5, "end": "repeat", "bonus": "attack", "source": "own notes, punch" },
    { "action": 9, "speed": 0.125, "end": "repeat", "bonus": "none", "source": "own notes, shock" },
    { "action": 10, "speed": 2, "end": "stop", "bonus": "none", "source": "own notes, fall" },
    { "action": 11, "speed": 0.375, "end": "repeat", "bonus": "none", "source": "own notes, wait" },
    { "action": 12, "speed": 0.625, "end": "repeat", "bonus": "attack", "source": "own notes, swing" }
  ],
  "classes": [
    {
      "id": "archer",
      "states": { "idle": 5, "walk": 6, "run": 7, "punch": 8, "shock": 9, "death": 10 },
      "walkSpeed": 0.5, "runSpeed": 0.625,
      "hairPulse": false,
      "forms": [
        { "name": "Archer", "parts": { "head": "body/head01", "armor": "body/armor01", "pants": "body/pants01", "gloves": "body/gloves01", "boots": "body/boots01" } }
      ],
      "source": "own notes, archers"
    },
    {
      "id": "brawler",
      "states": { "death": 10, "shock": 9, "punch": 8, "run": 7, "walk": 6, "idle": 11 },
      "walkSpeed": 0.375, "runSpeed": 0.25,
      "hairPulse": true,
      "forms": [
        { "name": "Brawler", "parts": { "head": "body/head02", "armor": "body/armor02", "pants": "body/pants02", "gloves": "body/gloves02", "boots": "body/boots02" } },
        { "name": "Iron Brawler", "parts": { "boots": "body/boots12", "gloves": "body/gloves12", "pants": "body/pants12", "armor": "body/armor12", "head": "Body/Head12" } }
      ],
      "source": "own notes, brawlers"
    }
  ],
  "monsterModels": [
    {
      "id": "crab", "model": "beast/crab", "textures": "beast",
      "actions": [ { "speed": 0.25, "end": "repeat" }, { "speed": 0.5, "end": "repeat" },
                   { "speed": 1, "end": "repeat" }, { "speed": 0.75, "end": "repeat" },
                   { "speed": 0.375, "end": "repeat" }, { "speed": 0.625, "end": "repeat" },
                   { "speed": 1.25, "end": "stop" } ],
      "source": "own notes, crabs"
    },
    {
      "id": "moth", "model": "beast/moth", "textures": "wings",
      "actions": [ { "speed": 0.125, "end": "repeat" }, { "speed": 0.0625, "end": "stop" },
                   { "speed": 3, "end": "repeat" }, { "speed": 0.875, "end": "repeat" },
                   { "speed": 4, "end": "repeat" }, { "speed": 0.1875, "end": "repeat" },
                   { "speed": 2.5, "end": "stop" } ],
      "source": "own notes, moths"
    }
  ],
  "monsters": [
    { "number": 40, "name": "Sand Crab", "map": "Dunes", "level": 3, "model": "crab",
      "hiddenMesh": 0, "lookLevel": 0, "source": "own notes, sand crab" },
    { "number": 41, "name": "Elder Crab", "map": "Dunes", "level": 9,
      "model": "crab", "lookLevel": 1, "source": "own notes, elder crab" },
    { "number": 7, "name": "Glow Moth", "map": "Old Grotto", "level": 21, "model": "moth",
      "hiddenMesh": 1, "glowMesh": 2, "glowStrength": 0.5, "lookLevel": 3, "source": "own notes, glow moth" },
    { "number": 300, "name": "Bone Walker", "map": "Crypt", "level": 40, "lookLevel": 0,
      "body": { "class": "brawler", "parts": ["bones/walker", "bones/skull"], "textures": "bones",
                "states": { "idle": 11, "safeIdle": 5, "walk": 6, "run": 7, "attack1": 8, "attack2": 12,
                            "shock": 9, "appear": 10 } },
      "source": "own notes, bone walker" }
  ]
})";

struct Change {
    std::string_view from;
    std::string_view to;
};

// kText with each `from` changed into its `to`, in order. Each `from` is once in the text as it is then, so
// the change goes where the test means.
[[nodiscard]] std::string Changed(std::initializer_list<Change> changes) {
    std::string text(kText);
    for (const Change& change : changes) {
        INFO("the text to change: ", change.from);
        const std::size_t at = text.find(change.from);
        REQUIRE(at != std::string::npos);
        REQUIRE(text.find(change.from, at + 1) == std::string::npos);
        text.replace(at, change.from.size(), change.to);
    }
    return text;
}

[[nodiscard]] CharactersData Read(std::string_view text) {
    auto data = ReadCharactersData(text);
    INFO("the reason: ", data ? std::string() : data.error().message);
    REQUIRE(data.has_value());
    return std::move(*data);
}

void CheckRefused(std::string_view text, std::string_view reason) {
    const auto data = ReadCharactersData(text);
    REQUIRE_FALSE(data.has_value());
    CHECK(data.error().message == reason);
}

struct Refused {
    std::string_view from;
    std::string_view to;
    std::string_view reason;
};

void CheckRefusals(std::initializer_list<Refused> refusals) {
    for (const Refused& refused : refusals) {
        CAPTURE(refused.from);
        CAPTURE(refused.to);
        CheckRefused(Changed({{refused.from, refused.to}}), refused.reason);
    }
}

using Parts = std::array<std::string, mu::characters::kBodyPartCount>;

} // namespace

TEST_CASE("[0006-CA-04] the characters data reads the player and each of its actions") {
    const CharactersData data = Read(kText);
    CHECK(data.player.model == "body/frame");
    CHECK(data.player.textures == "body");

    struct Expected {
        std::uint16_t action;
        float speed;
        ClipEnd end;
        SpeedBonus bonus;
        std::string_view source;
    };
    const std::array<Expected, 8> expected{{
        {5, 0.25F, ClipEnd::Repeat, SpeedBonus::None, "own notes, idle"},
        {6, 0.5F, ClipEnd::Repeat, SpeedBonus::None, "own notes, walk"},
        {7, 0.75F, ClipEnd::Repeat, SpeedBonus::None, "own notes, run"},
        {8, 1.5F, ClipEnd::Repeat, SpeedBonus::Attack, "own notes, punch"},
        {9, 0.125F, ClipEnd::Repeat, SpeedBonus::None, "own notes, shock"},
        {10, 2.0F, ClipEnd::StopAtEnd, SpeedBonus::None, "own notes, fall"},
        {11, 0.375F, ClipEnd::Repeat, SpeedBonus::None, "own notes, wait"},
        {12, 0.625F, ClipEnd::Repeat, SpeedBonus::Attack, "own notes, swing"},
    }};
    REQUIRE(data.playerActions.size() == expected.size());
    for (std::size_t index = 0; index < expected.size(); ++index) {
        CAPTURE(index);
        CHECK(data.playerActions[index].action == expected[index].action);
        CHECK(data.playerActions[index].timing.speed == expected[index].speed);
        CHECK(data.playerActions[index].timing.end == expected[index].end);
        CHECK(data.playerActions[index].bonus == expected[index].bonus);
        CHECK(data.playerActions[index].source == expected[index].source);
    }
}

TEST_CASE("[0006-CA-04] the characters data reads each class, its states in any order and its forms") {
    const CharactersData data = Read(kText);
    REQUIRE(data.classes.size() == 2);

    const auto& archer = data.classes[0];
    CHECK(archer.id == "archer");
    CHECK(archer.states == std::array<std::uint16_t, 6>{5, 6, 7, 8, 9, 10});
    CHECK(archer.walkSpeed == 0.5F);
    CHECK(archer.runSpeed == 0.625F);
    CHECK_FALSE(archer.hairPulse);
    REQUIRE(archer.forms.size() == 1);
    CHECK(archer.forms[0].name == "Archer");
    CHECK(archer.forms[0].parts ==
          Parts{"body/head01", "body/armor01", "body/pants01", "body/gloves01", "body/boots01"});
    CHECK(archer.source == "own notes, archers");

    // The states and the parts come in the order of their enums, whatever the order of the text; a name of
    // the cache stays as the text writes it.
    const auto& brawler = data.classes[1];
    CHECK(brawler.id == "brawler");
    CHECK(brawler.states == std::array<std::uint16_t, 6>{11, 6, 7, 8, 9, 10});
    CHECK(brawler.walkSpeed == 0.375F);
    CHECK(brawler.runSpeed == 0.25F);
    CHECK(brawler.hairPulse);
    REQUIRE(brawler.forms.size() == 2);
    CHECK(brawler.forms[0].name == "Brawler");
    CHECK(brawler.forms[0].parts ==
          Parts{"body/head02", "body/armor02", "body/pants02", "body/gloves02", "body/boots02"});
    CHECK(brawler.forms[1].name == "Iron Brawler");
    CHECK(brawler.forms[1].parts ==
          Parts{"Body/Head12", "body/armor12", "body/pants12", "body/gloves12", "body/boots12"});
    CHECK(brawler.source == "own notes, brawlers");
}

TEST_CASE("[0006-CA-04] the characters data reads each monster model with its 7 actions") {
    const CharactersData data = Read(kText);
    REQUIRE(data.monsterModels.size() == 2);

    struct Expected {
        float speed;
        ClipEnd end;
    };
    const auto check = [](const mu::characters::MonsterModel& model, const std::array<Expected, 7>& actions) {
        for (std::size_t action = 0; action < actions.size(); ++action) {
            CAPTURE(action);
            CHECK(model.actions[action].speed == actions[action].speed);
            CHECK(model.actions[action].end == actions[action].end);
        }
    };

    const auto& crab = data.monsterModels[0];
    CHECK(crab.id == "crab");
    CHECK(crab.look.model == "beast/crab");
    CHECK(crab.look.textures == "beast");
    check(crab, {{{0.25F, ClipEnd::Repeat},
                  {0.5F, ClipEnd::Repeat},
                  {1.0F, ClipEnd::Repeat},
                  {0.75F, ClipEnd::Repeat},
                  {0.375F, ClipEnd::Repeat},
                  {0.625F, ClipEnd::Repeat},
                  {1.25F, ClipEnd::StopAtEnd}}});
    CHECK(crab.source == "own notes, crabs");

    const auto& moth = data.monsterModels[1];
    CHECK(moth.id == "moth");
    CHECK(moth.look.model == "beast/moth");
    CHECK(moth.look.textures == "wings");
    check(moth, {{{0.125F, ClipEnd::Repeat},
                  {0.0625F, ClipEnd::StopAtEnd},
                  {3.0F, ClipEnd::Repeat},
                  {0.875F, ClipEnd::Repeat},
                  {4.0F, ClipEnd::Repeat},
                  {0.1875F, ClipEnd::Repeat},
                  {2.5F, ClipEnd::StopAtEnd}}});
    CHECK(moth.source == "own notes, moths");
}

TEST_CASE("[0006-CA-04] the characters data reads each monster, with a monster model or with a body") {
    const CharactersData data = Read(kText);
    REQUIRE(data.monsters.size() == 4);

    // The monsters stay in the order of the text, whatever their numbers.
    const auto& sandCrab = data.monsters[0];
    CHECK(sandCrab.number == 40);
    CHECK(sandCrab.name == "Sand Crab");
    CHECK(sandCrab.map == "Dunes");
    CHECK(sandCrab.level == 3);
    REQUIRE(std::holds_alternative<MonsterModelIndex>(sandCrab.figure));
    CHECK(std::get<MonsterModelIndex>(sandCrab.figure).index == 0);
    CHECK(sandCrab.hiddenMesh == 0);
    CHECK_FALSE(sandCrab.glow.has_value());
    CHECK(sandCrab.lookLevel == 0);
    CHECK(sandCrab.source == "own notes, sand crab");

    const auto& elderCrab = data.monsters[1];
    CHECK(elderCrab.number == 41);
    CHECK(elderCrab.map == "Dunes");
    CHECK(elderCrab.level == 9);
    REQUIRE(std::holds_alternative<MonsterModelIndex>(elderCrab.figure));
    CHECK(std::get<MonsterModelIndex>(elderCrab.figure).index == 0);
    CHECK_FALSE(elderCrab.hiddenMesh.has_value());
    CHECK_FALSE(elderCrab.glow.has_value());
    CHECK(elderCrab.lookLevel == 1);

    const auto& glowMoth = data.monsters[2];
    CHECK(glowMoth.number == 7);
    CHECK(glowMoth.name == "Glow Moth");
    CHECK(glowMoth.map == "Old Grotto");
    CHECK(glowMoth.level == 21);
    REQUIRE(std::holds_alternative<MonsterModelIndex>(glowMoth.figure));
    CHECK(std::get<MonsterModelIndex>(glowMoth.figure).index == 1);
    CHECK(glowMoth.hiddenMesh == 1);
    REQUIRE(glowMoth.glow.has_value());
    CHECK(glowMoth.glow->mesh == 2);
    CHECK(glowMoth.glow->strength == 0.5F);
    CHECK(glowMoth.lookLevel == 3);

    const auto& boneWalker = data.monsters[3];
    CHECK(boneWalker.number == 300);
    CHECK(boneWalker.name == "Bone Walker");
    CHECK(boneWalker.map == "Crypt");
    CHECK(boneWalker.level == 40);
    REQUIRE(std::holds_alternative<MonsterBody>(boneWalker.figure));
    const auto& body = std::get<MonsterBody>(boneWalker.figure);
    CHECK(body.characterClass == 1);
    CHECK(body.parts == std::vector<std::string>{"bones/walker", "bones/skull"});
    CHECK(body.textures == "bones");
    CHECK(body.states == std::array<std::uint16_t, 8>{11, 5, 6, 7, 8, 12, 9, 10});
    CHECK_FALSE(boneWalker.hiddenMesh.has_value());
    CHECK_FALSE(boneWalker.glow.has_value());
    CHECK(boneWalker.lookLevel == 0);
    CHECK(boneWalker.source == "own notes, bone walker");
}

TEST_CASE("[0006-CA-04] the characters data takes the edges of each range") {
    const CharactersData data = Read(Changed({
        {R"("action": 8, "speed": 1.5)", R"("action": 0, "speed": 10)"},
        {R"("idle": 5, "walk": 6, "run": 7, "punch": 8)", R"("idle": 5, "walk": 6, "run": 7, "punch": 0)"},
        {R"("punch": 8, "run": 7)", R"("punch": 0, "run": 7)"},
        {R"("attack1": 8)", R"("attack1": 0)"},
        {R"("action": 12,)", R"("action": 65535,)"},
        {R"("attack2": 12)", R"("attack2": 65535)"},
        {R"("walkSpeed": 0.5)", R"("walkSpeed": 0)"},
        {R"({ "speed": 4, "end")", R"({ "speed": 0, "end")"},
        {R"("number": 40,)", R"("number": 0,)"},
        {R"("number": 300,)", R"("number": 65535,)"},
        {R"("hiddenMesh": 1, "glowMesh": 2, "glowStrength": 0.5)",
         R"("hiddenMesh": 65535, "glowMesh": 0, "glowStrength": 1)"},
        {R"("level": 3,)", R"("level": 0,)"},
        {R"("level": 40,)", R"("level": 65535,)"},
    }));
    CHECK(data.playerActions[3].action == 0);
    CHECK(data.playerActions[3].timing.speed == 10.0F);
    CHECK(data.playerActions[7].action == 65535);
    CHECK(data.classes[0].walkSpeed == 0.0F);
    CHECK(data.monsterModels[1].actions[4].speed == 0.0F);
    CHECK(data.monsters[0].number == 0);
    CHECK(data.monsters[3].number == 65535);
    CHECK(data.monsters[2].hiddenMesh == 65535);
    REQUIRE(data.monsters[2].glow.has_value());
    CHECK(data.monsters[2].glow->mesh == 0);
    CHECK(data.monsters[2].glow->strength == 1.0F);
    CHECK(std::get<MonsterBody>(data.monsters[3].figure).states[4] == 0);
    CHECK(data.monsters[0].level == 0);
    CHECK(data.monsters[3].level == 65535);

    // A strength of 0 is also a strength, and a class may have 3 forms.
    const CharactersData more = Read(Changed({
        {R"("glowStrength": 0.5)", R"("glowStrength": 0)"},
        {R"({ "name": "Iron Brawler",)",
         R"({ "name": "Gold Brawler", "parts": { "head": "body/head22", "armor": "body/armor22", "pants": "body/pants22", "gloves": "body/gloves22", "boots": "body/boots22" } },
        { "name": "Iron Brawler",)"},
    }));
    REQUIRE(more.monsters[2].glow.has_value());
    CHECK(more.monsters[2].glow->strength == 0.0F);
    REQUIRE(more.classes[1].forms.size() == 3);
    CHECK(more.classes[1].forms[1].name == "Gold Brawler");
    CHECK(more.classes[1].forms[2].name == "Iron Brawler");
}

TEST_CASE("[0006-CA-04] the characters data refuses a text that is not JSON with the reason of the core") {
    CheckRefused("", "the text has no value, at line 1, column 1");
    // A file cut in the middle, here right after the start of the list of the actions, on line 4.
    const std::string_view list = R"("playerActions": [)";
    CheckRefused(kText.substr(0, kText.find(list) + list.size()),
                 "the text ends in the middle of the value, at line 4, column 21");
    // A speed that is not finite never reaches the reader of the data.
    CheckRefused(Changed({{R"("action": 7, "speed": 0.75)", R"("action": 7, "speed": 1e999)"}}),
                 "the number does not fit in a finite double, at line 7, column 29");
}

TEST_CASE("[0006-CA-04] the characters data refuses a missing field and a field of another kind") {
    CheckRefused("[]", "the root: is a list, not an object");
    CheckRefused(R"({"format": 1, "player": null})", "player: is null, not an object");
    CheckRefusals({
        {.from = R"("format": 1,)", .to = "", .reason = "format: is missing"},
        {.from = R"("player": { "model": "body/frame", "textures": "body" },)",
         .to = "",
         .reason = "player: is missing"},
        {.from = R"("model": "body/frame", )", .to = "", .reason = "player.model: is missing"},
        {.from = R"("player": { "model": "body/frame", "textures": "body" })",
         .to = R"("player": ["body/frame"])",
         .reason = "player: is a list, not an object"},
        {.from = R"("action": 7,)",
         .to = R"("action": null,)",
         .reason = "playerActions[2].action: is null, not a number"},
        {.from = R"("action": 9, "speed": 0.125)",
         .to = R"("action": 9, "speed": "slow")",
         .reason = "playerActions[4].speed: is a text, not a number"},
        {.from = R"("walkSpeed": 0.5, )", .to = "", .reason = "classes[0].walkSpeed: is missing"},
        {.from = R"("hairPulse": true)",
         .to = R"("hairPulse": "yes")",
         .reason = "classes[1].hairPulse: is a text, not true or false"},
        {.from = R"("name": "Archer")",
         .to = R"("name": 1)",
         .reason = "classes[0].forms[0].name: is a number, not a text"},
        {.from = R"("source": "own notes, moths")",
         .to = R"("source": false)",
         .reason = "monsterModels[1].source: is true or false, not a text"},
        {.from = R"({ "speed": 0.875, "end": "repeat" })",
         .to = R"({ "speed": 0.875 })",
         .reason = "monsterModels[1].actions[3].end: is missing"},
        {.from = R"({ "speed": 3, "end": "repeat" })",
         .to = "3",
         .reason = "monsterModels[1].actions[2]: is a number, not an object"},
        {.from = R"(, "source": "own notes, elder crab")",
         .to = "",
         .reason = "monsters[1].source: is missing"},
        {.from = R"("model": "crab", "lookLevel": 1, )",
         .to = R"("model": "crab", )",
         .reason = "monsters[1].lookLevel: is missing"},
        {.from = R"("parts": ["bones/walker", "bones/skull"])",
         .to = R"("parts": "bones/walker")",
         .reason = "monsters[3].body.parts: is a text, not a list"},
        {.from = R"("textures": "bones")",
         .to = R"("textures": ["bones"])",
         .reason = "monsters[3].body.textures: is a list, not a text"},
    });
}

TEST_CASE("[0006-CA-04] the characters data refuses a field that the format does not know") {
    CheckRefusals({
        {.from = R"("format": 1,)",
         .to = R"("format": 1, "version": 2,)",
         .reason = "version: is not a field of the format"},
        {.from = R"("textures": "body" })",
         .to = R"("textures": "body", "scale": 1 })",
         .reason = "player.scale: is not a field of the format"},
        {.from = R"("source": "own notes, wait" })",
         .to = R"("source": "own notes, wait", "loop": true })",
         .reason = "playerActions[6].loop: is not a field of the format"},
        {.from = R"("hairPulse": false,)",
         .to = R"("hairPulse": false, "wings": [],)",
         .reason = "classes[0].wings: is not a field of the format"},
        {.from = R"("shock": 9, "death": 10 })",
         .to = R"("shock": 9, "death": 10, "sleep": 9 })",
         .reason = "classes[0].states.sleep: is not a field of the format"},
        {.from = R"("boots": "body/boots01" })",
         .to = R"("boots": "body/boots01", "cape": "body/cape01" })",
         .reason = "classes[0].forms[0].parts.cape: is not a field of the format"},
        {.from = R"({ "speed": 1.25, "end": "stop" })",
         .to = R"({ "speed": 1.25, "end": "stop", "source": "x" })",
         .reason = "monsterModels[0].actions[6].source: is not a field of the format"},
        {.from = R"("hiddenMesh": 0, "lookLevel": 0,)",
         .to = R"("hiddenMesh": 0, "lookLevel": 0, "scale": 2,)",
         .reason = "monsters[0].scale: is not a field of the format"},
        {.from = R"("shock": 9, "appear": 10)",
         .to = R"("shock": 9, "appear": 10, "dance": 5)",
         .reason = "monsters[3].body.states.dance: is not a field of the format"},
    });
}

TEST_CASE("[0006-CA-04] the characters data refuses a format other than 1, before any other field") {
    CheckRefusals({
        {.from = R"("format": 1,)",
         .to = R"("format": 2,)",
         .reason = "format: is not 1, the only format that this reader reads"},
        {.from = R"("format": 1,)",
         .to = R"("format": 1.0,)",
         .reason = "format: is not 1, the only format that this reader reads"},
        {.from = R"("format": 1,)", .to = R"("format": "1",)", .reason = "format: is a text, not a number"},
        {.from = R"("format": 1,)",
         .to = R"("format": 2, "version": 2,)",
         .reason = "format: is not 1, the only format that this reader reads"},
    });
}

TEST_CASE("[0006-CA-04] the characters data refuses a speed outside 0 to 10") {
    CheckRefusals({
        {.from = R"("action": 8, "speed": 1.5)",
         .to = R"("action": 8, "speed": 10.5)",
         .reason = "playerActions[3].speed: is outside 0 to 10"},
        {.from = R"("action": 9, "speed": 0.125)",
         .to = R"("action": 9, "speed": -0.125)",
         .reason = "playerActions[4].speed: is outside 0 to 10"},
        {.from = R"("walkSpeed": 0.375)",
         .to = R"("walkSpeed": 11)",
         .reason = "classes[1].walkSpeed: is outside 0 to 10"},
        {.from = R"("runSpeed": 0.625)",
         .to = R"("runSpeed": -1)",
         .reason = "classes[0].runSpeed: is outside 0 to 10"},
        {.from = R"({ "speed": 4, "end")",
         .to = R"({ "speed": 10.000001, "end")",
         .reason = "monsterModels[1].actions[4].speed: is outside 0 to 10"},
    });
}

TEST_CASE("[0006-CA-04] the characters data refuses an end and a bonus that do not exist") {
    CheckRefusals({
        {.from = R"("speed": 2, "end": "stop")",
         .to = R"("speed": 2, "end": "hold")",
         .reason = "playerActions[5].end: is neither repeat nor stop"},
        {.from = R"({ "speed": 0.0625, "end": "stop" })",
         .to = R"({ "speed": 0.0625, "end": "Stop" })",
         .reason = "monsterModels[1].actions[1].end: is neither repeat nor stop"},
        {.from = R"("bonus": "attack", "source": "own notes, swing")",
         .to = R"("bonus": "magic", "source": "own notes, swing")",
         .reason = "playerActions[7].bonus: is neither none nor attack"},
        {.from = R"("bonus": "none", "source": "own notes, idle")",
         .to = R"("bonus": "", "source": "own notes, idle")",
         .reason = "playerActions[0].bonus: is neither none nor attack"},
    });
}

TEST_CASE("[0006-CA-04] the characters data refuses an action that repeats or that is not a whole number") {
    CheckRefusals({
        {.from = R"("action": 12,)",
         .to = R"("action": 6,)",
         .reason = "playerActions[7].action: the action 6 is already at playerActions[1]"},
        {.from = R"("action": 11,)",
         .to = R"("action": 65536,)",
         .reason = "playerActions[6].action: is outside 0 to 65535"},
        {.from = R"("action": 5,)",
         .to = R"("action": -1,)",
         .reason = "playerActions[0].action: is outside 0 to 65535"},
        {.from = R"("action": 7,)",
         .to = R"("action": 7.5,)",
         .reason = "playerActions[2].action: is not written as a whole number"},
        {.from = R"("action": 7,)",
         .to = R"("action": 7.0,)",
         .reason = "playerActions[2].action: is not written as a whole number"},
    });
}

TEST_CASE("[0006-CA-04] the characters data refuses a state whose action is not in playerActions") {
    CheckRefusals({
        {.from = R"("idle": 5, "walk": 6)",
         .to = R"("idle": 4, "walk": 6)",
         .reason = "classes[0].states.idle: the action 4 is not in playerActions"},
        {.from = R"("attack2": 12)",
         .to = R"("attack2": 13)",
         .reason = "monsters[3].body.states.attack2: the action 13 is not in playerActions"},
        {.from = R"("punch": 8, "run": 7)",
         .to = R"("punch": 70000, "run": 7)",
         .reason = "classes[1].states.punch: is outside 0 to 65535"},
    });
}

TEST_CASE("[0006-CA-04] the characters data refuses a class or a body without each of its states") {
    CheckRefusals({
        {.from = R"(, "death": 10 })", .to = " }", .reason = "classes[0].states.death: is missing"},
        {.from = R"("death": 10, "shock": 9, )",
         .to = R"("death": 10, )",
         .reason = "classes[1].states.shock: is missing"},
        {.from = R"(, "appear": 10)", .to = "", .reason = "monsters[3].body.states.appear: is missing"},
        {.from = R"("idle": 11, "safeIdle": 5, )",
         .to = R"("idle": 11, )",
         .reason = "monsters[3].body.states.safeIdle: is missing"},
    });
}

TEST_CASE("[0006-CA-04] the characters data refuses a class without a form or with more than 3") {
    CheckRefusals({
        {.from =
             R"({ "name": "Archer", "parts": { "head": "body/head01", "armor": "body/armor01", "pants": "body/pants01", "gloves": "body/gloves01", "boots": "body/boots01" } })",
         .to = "",
         .reason = "classes[0].forms: has 0 forms, but a class has 1 to 3"},
        {.from = R"({ "name": "Iron Brawler",)",
         .to = R"({ "name": "Gold Brawler", "parts": {} }, { "name": "Iron Brawler", "parts": {} },
        { "name": "Iron Brawler",)",
         .reason = "classes[1].forms: has 4 forms, but a class has 1 to 3"},
    });
}

TEST_CASE("[0006-CA-04] the characters data refuses a form without one of its 5 parts") {
    CheckRefusals({
        {.from = R"("parts": { "head": "body/head01", )",
         .to = R"("parts": { )",
         .reason = "classes[0].forms[0].parts.head: is missing"},
        {.from = R"("gloves": "body/gloves12", )",
         .to = "",
         .reason = "classes[1].forms[1].parts.gloves: is missing"},
        {.from = R"("pants": "body/pants02", )",
         .to = "",
         .reason = "classes[1].forms[0].parts.pants: is missing"},
        {.from = R"(, "boots": "body/boots02")",
         .to = "",
         .reason = "classes[1].forms[0].parts.boots: is missing"},
        {.from = R"("armor": "body/armor01", )",
         .to = "",
         .reason = "classes[0].forms[0].parts.armor: is missing"},
    });
}

TEST_CASE("[0006-CA-04] the characters data refuses a name that does not make a path of the cache") {
    CheckRefusals({
        {.from = R"("model": "body/frame")",
         .to = R"("model": "")",
         .reason = "player.model: the field needs the name of a model, such as monster/monster01, not ''"},
        {.from = R"("model": "beast/moth")",
         .to = R"("model": "beast/")",
         .reason =
             "monsterModels[1].model: the field needs the name of a model, such as monster/monster01, not "
             "'beast/'"},
        {.from = R"("head": "body/head02")",
         .to = R"("head": "body/../head02")",
         .reason =
             "classes[1].forms[0].parts.head: the field needs the name of a model in the cache: the model "
             "models/body/../head02.nxmodel has the part .. at its byte 12"},
        {.from = R"("bones/skull")",
         .to = R"("bones\\skull")",
         .reason =
             R"(monsters[3].body.parts[1]: the field needs the name of a model in the cache: the model models/bones\skull.nxmodel has the character \ at its byte 12)"},
        {.from = R"("textures": "wings")",
         .to = R"("textures": "")",
         .reason =
             "monsterModels[1].textures: the folder of textures textures/ has an empty part at its byte 9"},
        {.from = R"("textures": "body")",
         .to = R"("textures": "a:b")",
         .reason = "player.textures: the folder of textures textures/a:b has the character : at its byte 10"},
        {.from = R"("textures": "bones")",
         .to = R"("textures": "bones/../..")",
         .reason =
             "monsters[3].body.textures: the folder of textures textures/bones/../.. has the part .. at its "
             "byte 15"},
    });
}

TEST_CASE("[0006-CA-04] the characters data refuses a monster model without exactly 7 actions") {
    CheckRefusals({
        {.from = R"(, { "speed": 0.5, "end": "repeat" })",
         .to = "",
         .reason = "monsterModels[0].actions: has 6 actions, but a monster model has 7"},
        {.from = R"({ "speed": 2.5, "end": "stop" })",
         .to = R"({ "speed": 2.5, "end": "stop" }, { "speed": 1, "end": "stop" })",
         .reason = "monsterModels[1].actions: has 8 actions, but a monster model has 7"},
    });
}

TEST_CASE(
    "[0006-CA-04] the characters data refuses a class, a monster model or a monster number that repeats") {
    CheckRefusals({
        {.from = R"("id": "brawler")",
         .to = R"("id": "archer")",
         .reason = "classes[1].id: the id 'archer' is already at classes[0]"},
        {.from = R"("id": "moth")",
         .to = R"("id": "crab")",
         .reason = "monsterModels[1].id: the id 'crab' is already at monsterModels[0]"},
        {.from = R"("number": 41,)",
         .to = R"("number": 40,)",
         .reason = "monsters[1].number: the number 40 is already at monsters[0]"},
        {.from = R"("number": 300,)",
         .to = R"("number": 7,)",
         .reason = "monsters[3].number: the number 7 is already at monsters[2]"},
        {.from = R"("number": 300,)",
         .to = R"("number": 65536,)",
         .reason = "monsters[3].number: is outside 0 to 65535"},
    });
}

TEST_CASE("[0006-CA-04] the characters data refuses a monster whose model or class does not exist") {
    CheckRefusals({
        {.from = R"("model": "crab", "lookLevel": 1)",
         .to = R"("model": "shrimp", "lookLevel": 1)",
         .reason = "monsters[1].model: no monster model has the id 'shrimp'"},
        {.from = R"("model": "moth")",
         .to = R"("model": "Moth")",
         .reason = "monsters[2].model: no monster model has the id 'Moth'"},
        {.from = R"("class": "brawler")",
         .to = R"("class": "mage")",
         .reason = "monsters[3].body.class: no class has the id 'mage'"},
        {.from = R"("parts": ["bones/walker", "bones/skull"])",
         .to = R"("parts": [])",
         .reason = "monsters[3].body.parts: has 0 models, but a body has at least 1"},
    });
}

TEST_CASE("[0006-CA-04] the characters data refuses a monster without a model and a body, or with both") {
    CheckRefusals({
        {.from = R"("model": "crab", "lookLevel": 1, )",
         .to = R"("lookLevel": 1, )",
         .reason = "monsters[1]: has neither a model nor a body"},
        {.from = R"("name": "Bone Walker",)",
         .to = R"("name": "Bone Walker", "model": "crab",)",
         .reason = "monsters[3]: has both a model and a body"},
    });
}

TEST_CASE(
    "[0006-CA-04] the characters data refuses a monster without its map or its level, an empty map and a "
    "level that is not a whole number of 0 to 65535") {
    CheckRefusals({
        {.from = R"("map": "Dunes", "level": 9,)",
         .to = R"("level": 9,)",
         .reason = "monsters[1].map: is missing"},
        {.from = R"("map": "Crypt", "level": 40, )",
         .to = R"("map": "Crypt", )",
         .reason = "monsters[3].level: is missing"},
        {.from = R"("map": "Old Grotto")",
         .to = R"("map": 3)",
         .reason = "monsters[2].map: is a number, not a text"},
        {.from = R"("map": "Crypt")", .to = R"("map": " ")", .reason = "monsters[3].map: is empty"},
        {.from = R"("map": "Old Grotto")", .to = R"("map": "")", .reason = "monsters[2].map: is empty"},
        {.from = R"("level": 3,)",
         .to = R"("level": "3",)",
         .reason = "monsters[0].level: is a text, not a number"},
        {.from = R"("level": 21,)",
         .to = R"("level": -1,)",
         .reason = "monsters[2].level: is outside 0 to 65535"},
        {.from = R"("level": 21,)",
         .to = R"("level": 65536,)",
         .reason = "monsters[2].level: is outside 0 to 65535"},
        {.from = R"("level": 9,)",
         .to = R"("level": 9.5,)",
         .reason = "monsters[1].level: is not written as a whole number"},
        {.from = R"("level": 9,)",
         .to = R"("level": 9.0,)",
         .reason = "monsters[1].level: is not written as a whole number"},
    });
}

TEST_CASE("[0006-CA-04] the characters data refuses a look level without a known light") {
    CheckRefusals({
        {.from = R"("lookLevel": 3,)",
         .to = R"("lookLevel": 2,)",
         .reason = "monsters[2].lookLevel: has no known light: only the look levels 0, 1 and 3 have one"},
        {.from = R"("model": "crab", "lookLevel": 1)",
         .to = R"("model": "crab", "lookLevel": 4)",
         .reason = "monsters[1].lookLevel: has no known light: only the look levels 0, 1 and 3 have one"},
        {.from = R"("lookLevel": 3,)",
         .to = R"("lookLevel": 256,)",
         .reason = "monsters[2].lookLevel: is outside 0 to 255"},
    });
}

TEST_CASE(
    "[0006-CA-04] the characters data refuses a glow mesh that is the hidden mesh, and a glow out of place") {
    CheckRefusals({
        {.from = R"("hiddenMesh": 1, "glowMesh": 2)",
         .to = R"("hiddenMesh": 2, "glowMesh": 2)",
         .reason = "monsters[2].glowMesh: is the same mesh as the hiddenMesh"},
        {.from = R"("glowMesh": 2, )",
         .to = "",
         .reason = "monsters[2].glowStrength: is there without a glowMesh"},
        {.from = R"(, "glowStrength": 0.5)", .to = "", .reason = "monsters[2].glowStrength: is missing"},
        {.from = R"("glowStrength": 0.5)",
         .to = R"("glowStrength": 1.5)",
         .reason = "monsters[2].glowStrength: is outside 0 to 1"},
        {.from = R"("glowStrength": 0.5)",
         .to = R"("glowStrength": -0.5)",
         .reason = "monsters[2].glowStrength: is outside 0 to 1"},
        {.from = R"("hiddenMesh": 0,)",
         .to = R"("hiddenMesh": 65536,)",
         .reason = "monsters[0].hiddenMesh: is outside 0 to 65535"},
        {.from = R"("name": "Bone Walker",)",
         .to = R"("name": "Bone Walker", "hiddenMesh": 0,)",
         .reason = "monsters[3].hiddenMesh: is for a monster model, and this monster has a body"},
        {.from = R"("name": "Bone Walker",)",
         .to = R"("name": "Bone Walker", "glowMesh": 1, "glowStrength": 1,)",
         .reason = "monsters[3].glowMesh: is for a monster model, and this monster has a body"},
    });
}

TEST_CASE("[0006-CA-04] the characters data refuses an empty source, id or name") {
    CheckRefusals({
        {.from = R"("source": "own notes, idle")",
         .to = R"("source": "")",
         .reason = "playerActions[0].source: is empty"},
        {.from = R"("source": "own notes, brawlers")",
         .to = R"("source": " ")",
         .reason = "classes[1].source: is empty"},
        {.from = R"("source": "own notes, crabs")",
         .to = R"("source": "")",
         .reason = "monsterModels[0].source: is empty"},
        {.from = R"("source": "own notes, bone walker")",
         .to = R"("source": "\t\n")",
         .reason = "monsters[3].source: is empty"},
        {.from = R"("id": "archer")", .to = R"("id": "")", .reason = "classes[0].id: is empty"},
        {.from = R"("id": "moth")", .to = R"("id": "  ")", .reason = "monsterModels[1].id: is empty"},
        {.from = R"("name": "Elder Crab")", .to = R"("name": "")", .reason = "monsters[1].name: is empty"},
        {.from = R"("name": "Iron Brawler")",
         .to = R"("name": "")",
         .reason = "classes[1].forms[1].name: is empty"},
    });
}
