// The data file of the repository, Games/MuOnline/Data/characters.json (CA-04 of slice 6): it is read whole
// by the reader of the data, it has the counts of the spec of the slice, and each number is the one of the
// tables of the knowledge center that the file cites, entry by entry (the spec of the animations, sections
// 3, 3.1, 3.2, 3.3, 8.1 to 8.5 and 9, and the spec of the light and the materials of the models, sections 3,
// 6 and 6.1; the plan of slice 6, "Fontes da central usadas"). The tables below are written from those
// sections apart from the file, so a number typed wrong in either of them fails here.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include <doctest/doctest.h>

#include "Mu/Characters/CharactersData.hpp"
#include "Nexum/Animation/FrameAdvance.hpp"
#include "RepositoryCharacters.hpp"

using mu::characters::CharactersData;
using mu::characters::MonsterBody;
using mu::characters::MonsterModelIndex;
using mu::characters::SpeedBonus;
using nexum::animation::ClipEnd;
using repository_characters::RepositoryData;

namespace {

// The forms of the classes, in the order of the file: the class, the name of the form and the end of the
// names of its 5 parts in the cache (the spec of the animations, section 9: the first form, then the second
// and the third, when the class has them).
struct ExpectedForm {
    std::string_view characterClass;
    std::string_view name;
    std::string_view suffix;
};
constexpr std::array<ExpectedForm, 18> kForms{{
    {"dark-wizard", "Dark Wizard", "01"},
    {"dark-wizard", "Soul Master", "201"},
    {"dark-wizard", "Grand Master", "301"},
    {"dark-knight", "Dark Knight", "02"},
    {"dark-knight", "Blade Knight", "202"},
    {"dark-knight", "Blade Master", "302"},
    {"fairy-elf", "Fairy Elf", "03"},
    {"fairy-elf", "Muse Elf", "203"},
    {"fairy-elf", "High Elf", "303"},
    {"magic-gladiator", "Magic Gladiator", "04"},
    {"magic-gladiator", "Duel Master", "304"},
    {"dark-lord", "Dark Lord", "05"},
    {"dark-lord", "Lord Emperor", "305"},
    {"summoner", "Summoner", "06"},
    {"summoner", "Bloody Summoner", "206"},
    {"summoner", "Dimension Master", "306"},
    {"rage-fighter", "Rage Fighter", "07"},
    {"rage-fighter", "Fist Master", "307"},
}};

using Parts = std::array<std::string, mu::characters::kBodyPartCount>;

// The 5 parts of a form in the folder of the player, in the order of BodyPart: the head, the armor, the
// pants, the gloves and the boots (the spec of the animations, section 9).
[[nodiscard]] Parts PartsOf(std::string_view suffix) {
    const auto part = [suffix](std::string_view piece) {
        return "player/" + std::string(piece) + "class" + std::string(suffix);
    };
    return {part("helm"), part("armor"), part("pant"), part("glove"), part("boot")};
}

// How each of the 7 actions of a monster model ends: only the death (6) stops at its end, and the Assassin
// also stops its second idle (1) (the spec of the animations, sections 8.3 and 8.5).
using MonsterEnds = std::array<ClipEnd, mu::characters::kMonsterActionCount>;
constexpr ClipEnd kRepeat = ClipEnd::Repeat;
constexpr ClipEnd kStop = ClipEnd::StopAtEnd;
constexpr MonsterEnds kDeathStops{kRepeat, kRepeat, kRepeat, kRepeat, kRepeat, kRepeat, kStop};
constexpr MonsterEnds kSecondIdleAndDeathStop{kRepeat, kStop, kRepeat, kRepeat, kRepeat, kRepeat, kStop};

// The monster models, in the order of the file, which is the one of the table of section 8.3 of the spec of
// the animations: the id, the model in the cache (section 8.2) and the speed of each of the 7 actions
// (section 8.3: the default of each action, or the value that the model takes in its place).
struct ExpectedModel {
    std::string_view id;
    std::string_view model;
    std::array<float, mu::characters::kMonsterActionCount> speeds;
    MonsterEnds ends;
};
constexpr std::array<ExpectedModel, 17> kMonsterModels{{
    {"bull-fighter", "monster/monster01", {0.25F, 0.2F, 0.34F, 0.33F, 0.33F, 0.5F, 0.55F}, kDeathStops},
    {"hound", "monster/monster02", {0.25F, 0.2F, 0.34F, 0.33F, 0.33F, 0.5F, 0.55F}, kDeathStops},
    {"budge-dragon", "monster/monster03", {0.25F, 0.2F, 0.7F, 0.33F, 0.33F, 0.5F, 0.55F}, kDeathStops},
    {"spider", "monster/monster10", {0.25F, 0.2F, 1.2F, 0.33F, 0.33F, 0.5F, 0.55F}, kDeathStops},
    {"lich", "monster/monster05", {0.25F, 0.2F, 0.34F, 0.33F, 0.33F, 0.5F, 0.55F}, kDeathStops},
    {"giant", "monster/monster06", {0.175F, 0.14F, 0.238F, 0.231F, 0.231F, 0.35F, 0.55F}, kDeathStops},
    {"goblin", "monster/monster20", {0.25F, 0.2F, 0.6F, 0.33F, 0.33F, 0.5F, 0.55F}, kDeathStops},
    {"chain-scorpion", "monster/monster21", {0.25F, 0.2F, 0.4F, 0.33F, 0.33F, 0.5F, 0.55F}, kDeathStops},
    {"beetle-monster", "monster/monster22", {0.25F, 0.2F, 0.5F, 0.33F, 0.33F, 0.5F, 0.55F}, kDeathStops},
    {"hunter", "monster/monster23", {0.25F, 0.2F, 0.34F, 0.33F, 0.33F, 0.5F, 0.55F}, kDeathStops},
    {"forest-monster", "monster/monster24", {0.25F, 0.2F, 0.34F, 0.33F, 0.33F, 0.5F, 0.55F}, kDeathStops},
    {"agon", "monster/monster25", {0.25F, 0.2F, 0.34F, 0.33F, 0.33F, 0.5F, 0.55F}, kDeathStops},
    {"stone-golem", "monster/monster26", {0.175F, 0.14F, 0.238F, 0.231F, 0.231F, 0.35F, 0.55F}, kDeathStops},
    {"worm", "monster/monster18", {0.25F, 0.2F, 0.5F, 0.33F, 0.33F, 0.5F, 0.55F}, kDeathStops},
    {"ice-monster", "monster/monster16", {0.25F, 0.2F, 0.34F, 0.33F, 0.33F, 0.5F, 0.55F}, kDeathStops},
    {"assassin",
     "monster/monster15",
     {0.25F, 0.35F, 0.34F, 0.33F, 0.33F, 0.5F, 0.55F},
     kSecondIdleAndDeathStop},
    {"ice-queen", "monster/monster19", {0.25F, 0.2F, 0.34F, 0.33F, 0.33F, 0.5F, 0.55F}, kDeathStops},
}};

// The monsters, in the order of the file, which is the one of the table of section 8.2 of the spec of the
// animations (the 8 of the first map, the 8 of the second and the 4 of the third, by their levels; section
// 8.1): the number on the server, the name, the map and the level on the server (the column "Mapa, nível" of
// section 8.2, values of the server, as section 8.1 says), the id of the monster model (none for the body of
// the Skeleton), the mesh left out (section 8.4), the mesh that glows (section 8.4; the strength is 1, the
// spec of the light and the materials, section 6.1) and the look level (section 8.4; the spec of the light
// and the materials, section 3, where 0 is the default).
struct ExpectedMonster {
    std::uint16_t number;
    std::string_view name;
    std::string_view map;
    std::uint16_t level;
    std::string_view model;
    std::optional<std::uint16_t> hiddenMesh;
    std::optional<std::uint16_t> glowMesh;
    std::uint8_t lookLevel;
};
constexpr std::array<ExpectedMonster, 20> kMonsters{{
    {3, "Spider", "Lorencia", 2, "spider", std::nullopt, std::nullopt, 0},
    {2, "Budge Dragon", "Lorencia", 4, "budge-dragon", std::nullopt, std::nullopt, 0},
    {0, "Bull Fighter", "Lorencia", 6, "bull-fighter", 0, std::nullopt, 0},
    {1, "Hound", "Lorencia", 9, "hound", 0, std::nullopt, 0},
    {4, "Elite Bull Fighter", "Lorencia", 12, "bull-fighter", std::nullopt, std::nullopt, 1},
    {6, "Lich", "Lorencia", 14, "lich", std::nullopt, std::nullopt, 0},
    {7, "Giant", "Lorencia", 17, "giant", std::nullopt, std::nullopt, 0},
    {14, "Skeleton", "Lorencia", 19, "", std::nullopt, std::nullopt, 0},
    {26, "Goblin", "Noria", 3, "goblin", std::nullopt, std::nullopt, 0},
    {27, "Chain Scorpion", "Noria", 5, "chain-scorpion", std::nullopt, std::nullopt, 0},
    {33, "Elite Goblin", "Noria", 8, "goblin", std::nullopt, std::nullopt, 1},
    {28, "Beetle Monster", "Noria", 10, "beetle-monster", std::nullopt, 1, 0},
    {29, "Hunter", "Noria", 13, "hunter", std::nullopt, std::nullopt, 0},
    {30, "Forest Monster", "Noria", 15, "forest-monster", std::nullopt, std::nullopt, 0},
    {31, "Agon", "Noria", 16, "agon", std::nullopt, std::nullopt, 0},
    {32, "Stone Golem", "Noria", 18, "stone-golem", std::nullopt, std::nullopt, 0},
    {24, "Worm", "Devias", 20, "worm", std::nullopt, std::nullopt, 0},
    {22, "Ice Monster", "Devias", 22, "ice-monster", std::nullopt, 0, 0},
    {21, "Assassin", "Devias", 26, "assassin", std::nullopt, std::nullopt, 0},
    {25, "Ice Queen", "Devias", 52, "ice-queen", std::nullopt, 2, 3},
}};

// The maps of the 20 monsters (the spec of the animations, section 8.1): the monsters that appear in each, by
// their numbers on the server, how many of them the slice takes (all 8 of the first two maps, and 4 of the
// third), and the lowest and the highest level of those it takes, which the table of section 8.1 gives for
// the first two maps and the list of the levels of the third, whose lowest is the Worm and highest the Ice
// Queen.
struct ExpectedMap {
    std::string_view name;
    std::set<std::uint16_t> numbers;
    std::size_t taken;
    std::uint16_t lowestLevel;
    std::uint16_t highestLevel;
};

} // namespace

TEST_CASE(
    "[0006-CA-04] the characters file of the repository is read whole, with the 16 actions of the player, "
    "the 7 classes and their 18 forms, the 17 monster models and the 20 monsters") {
    const CharactersData data = RepositoryData();
    CHECK(data.playerActions.size() == 16);
    CHECK(data.classes.size() == 7);
    CHECK(data.monsterModels.size() == 17);
    CHECK(data.monsters.size() == 20);

    // Each of the 90 parts once: no form takes the parts of another.
    std::size_t forms = 0;
    std::set<std::string> parts;
    for (const auto& characterClass : data.classes) {
        forms += characterClass.forms.size();
        for (const auto& form : characterClass.forms) {
            parts.insert(form.parts.begin(), form.parts.end());
        }
    }
    CHECK(forms == 18);
    CHECK(parts.size() == 90);
}

TEST_CASE(
    "[0006-CA-04] the characters file of the repository has the speed, the end and the bonus of each action "
    "of the player of the spec of the animations") {
    const CharactersData data = RepositoryData();
    CHECK(data.player.model == "player/player");
    CHECK(data.player.textures == "player");

    // The spec of the animations, section 3, with the actions that end (229 and 231) and the bonus A of
    // section 3.1 (38, 39 and 40). The walk and the run (15, 16, 17, 25 and 26) keep the speed of section 3,
    // which the class replaces with its own (section 3.2). The actions 4, 17, 26, 39, 40 and 229 are those of
    // the Skeleton (section 8.5).
    struct Expected {
        std::uint16_t action;
        float speed;
        ClipEnd end;
        SpeedBonus bonus;
    };
    const std::array<Expected, 16> expected{{
        {1, 0.28F, ClipEnd::Repeat, SpeedBonus::None},
        {2, 0.28F, ClipEnd::Repeat, SpeedBonus::None},
        {3, 0.24F, ClipEnd::Repeat, SpeedBonus::None},
        {4, 0.26F, ClipEnd::Repeat, SpeedBonus::None},
        {15, 0.30F, ClipEnd::Repeat, SpeedBonus::None},
        {16, 0.30F, ClipEnd::Repeat, SpeedBonus::None},
        {17, 0.30F, ClipEnd::Repeat, SpeedBonus::None},
        {25, 0.30F, ClipEnd::Repeat, SpeedBonus::None},
        {26, 0.30F, ClipEnd::Repeat, SpeedBonus::None},
        {38, 0.60F, ClipEnd::Repeat, SpeedBonus::Attack},
        {39, 0.25F, ClipEnd::Repeat, SpeedBonus::Attack},
        {40, 0.25F, ClipEnd::Repeat, SpeedBonus::Attack},
        {229, 0.32F, ClipEnd::StopAtEnd, SpeedBonus::None},
        {230, 0.40F, ClipEnd::Repeat, SpeedBonus::None},
        {231, 0.45F, ClipEnd::StopAtEnd, SpeedBonus::None},
        {283, 0.16F, ClipEnd::Repeat, SpeedBonus::None},
    }};
    REQUIRE(data.playerActions.size() == expected.size());
    for (std::size_t index = 0; index < expected.size(); ++index) {
        const auto& action = data.playerActions[index];
        CAPTURE(action.action);
        CHECK(action.action == expected[index].action);
        CHECK(action.timing.speed == expected[index].speed);
        CHECK(action.timing.end == expected[index].end);
        CHECK(action.bonus == expected[index].bonus);
    }
}

TEST_CASE(
    "[0006-CA-04] the characters file of the repository has each class of the spec of the animations, with "
    "the action of each state, the speeds of the walk and of the run, the hair and the parts of each form") {
    const CharactersData data = RepositoryData();

    // The action of each state in the order of ClassState (idle, walk, run, punch, shock and death;
    // section 3.3, outside the Chaos Castle), the speeds of the walk and of the run (section 3.2) and the
    // hair that pulses, only in the Dark Lord and its evolution (section 9).
    struct Expected {
        std::string_view id;
        std::array<std::uint16_t, mu::characters::kClassStateCount> states;
        float walkSpeed;
        float runSpeed;
        bool hairPulse;
    };
    const std::array<Expected, 7> expected{{
        {"dark-wizard", {1, 15, 25, 38, 230, 231}, 0.33F, 0.34F, false},
        {"dark-knight", {1, 15, 25, 38, 230, 231}, 0.33F, 0.34F, false},
        {"fairy-elf", {2, 16, 25, 38, 230, 231}, 0.33F, 0.34F, false},
        {"magic-gladiator", {1, 15, 25, 38, 230, 231}, 0.33F, 0.34F, false},
        {"dark-lord", {1, 15, 25, 38, 230, 231}, 0.33F, 0.34F, true},
        {"summoner", {3, 16, 25, 38, 230, 231}, 0.33F, 0.34F, false},
        {"rage-fighter", {283, 15, 25, 38, 230, 231}, 0.32F, 0.28F, false},
    }};
    REQUIRE(data.classes.size() == expected.size());

    std::size_t form = 0;
    for (std::size_t index = 0; index < expected.size(); ++index) {
        const auto& characterClass = data.classes[index];
        CAPTURE(characterClass.id);
        CHECK(characterClass.id == expected[index].id);
        CHECK(characterClass.states == expected[index].states);
        CHECK(characterClass.walkSpeed == expected[index].walkSpeed);
        CHECK(characterClass.runSpeed == expected[index].runSpeed);
        CHECK(characterClass.hairPulse == expected[index].hairPulse);

        for (const auto& read : characterClass.forms) {
            REQUIRE(form < kForms.size());
            CAPTURE(read.name);
            CHECK(kForms[form].characterClass == characterClass.id);
            CHECK(read.name == kForms[form].name);
            CHECK(read.parts == PartsOf(kForms[form].suffix));
            ++form;
        }
    }
    CHECK(form == kForms.size());
}

TEST_CASE("[0006-CA-04] the characters file of the repository has each monster model of the spec of the "
          "animations, "
          "with the speed and the end of each of its 7 actions") {
    const CharactersData data = RepositoryData();
    REQUIRE(data.monsterModels.size() == kMonsterModels.size());
    for (std::size_t index = 0; index < kMonsterModels.size(); ++index) {
        const auto& model = data.monsterModels[index];
        const ExpectedModel& expected = kMonsterModels[index];
        CAPTURE(model.id);
        CHECK(model.id == expected.id);
        CHECK(model.look.model == expected.model);
        // Each of the 17 takes its textures from the folder of the monsters (section 8.2).
        CHECK(model.look.textures == "monster");
        for (std::size_t action = 0; action < mu::characters::kMonsterActionCount; ++action) {
            CAPTURE(action);
            CHECK(model.actions[action].speed == expected.speeds[action]);
            CHECK(model.actions[action].end == expected.ends[action]);
        }
    }
}

TEST_CASE("[0006-CA-04] the characters file of the repository has each of the 20 monsters, with its map, its "
          "level, "
          "its model, its hidden mesh, its glow and its look level") {
    const CharactersData data = RepositoryData();
    REQUIRE(data.monsters.size() == kMonsters.size());
    for (std::size_t index = 0; index < kMonsters.size(); ++index) {
        const auto& monster = data.monsters[index];
        const ExpectedMonster& expected = kMonsters[index];
        CAPTURE(monster.name);
        CHECK(monster.number == expected.number);
        CHECK(monster.name == expected.name);
        CHECK(monster.map == expected.map);
        CHECK(monster.level == expected.level);
        if (expected.model.empty()) {
            CHECK(std::holds_alternative<MonsterBody>(monster.figure));
        } else {
            const auto* model = std::get_if<MonsterModelIndex>(&monster.figure);
            REQUIRE(model != nullptr);
            CHECK(data.monsterModels[model->index].id == expected.model);
        }
        CHECK(monster.hiddenMesh == expected.hiddenMesh);
        CHECK(monster.glow.has_value() == expected.glowMesh.has_value());
        if (monster.glow && expected.glowMesh) {
            CHECK(monster.glow->mesh == *expected.glowMesh);
            CHECK(monster.glow->strength == 1.0F);
        }
        CHECK(monster.lookLevel == expected.lookLevel);
    }
}

TEST_CASE(
    "[0006-CA-04] the characters file of the repository puts each monster in a map of section 8.1 of the "
    "spec of the animations, among the monsters that appear there, within the levels of that map") {
    const std::array<ExpectedMap, 3> maps{{
        {"Lorencia", {0, 1, 2, 3, 4, 6, 7, 14}, 8, 2, 19},
        {"Noria", {26, 27, 28, 29, 30, 31, 32, 33}, 8, 3, 18},
        {"Devias", {19, 20, 21, 22, 23, 24, 25}, 4, 20, 52},
    }};
    const CharactersData data = RepositoryData();
    REQUIRE(data.monsters.size() == kMonsters.size());
    for (const ExpectedMap& map : maps) {
        CAPTURE(map.name);
        std::size_t taken = 0;
        std::optional<std::uint16_t> lowest;
        std::optional<std::uint16_t> highest;
        for (const auto& monster : data.monsters) {
            if (monster.map != map.name) {
                continue;
            }
            CAPTURE(monster.name);
            CHECK(map.numbers.contains(monster.number));
            ++taken;
            lowest = lowest ? std::min(*lowest, monster.level) : monster.level;
            highest = highest ? std::max(*highest, monster.level) : monster.level;
        }
        CHECK(taken == map.taken);
        CHECK(lowest == map.lowestLevel);
        CHECK(highest == map.highestLevel);
    }
    // No monster is in a map outside section 8.1.
    for (const auto& monster : data.monsters) {
        CAPTURE(monster.name);
        CHECK(std::ranges::any_of(maps,
                                  [&monster](const ExpectedMap& map) { return monster.map == map.name; }));
    }
}

TEST_CASE("[0006-CA-04] the characters file of the repository draws the Skeleton with its body over the pose "
          "of the "
          "player, with the actions of the player in each state") {
    const CharactersData data = RepositoryData();
    REQUIRE(data.monsters.size() == kMonsters.size());
    const auto& skeleton = data.monsters[7];
    REQUIRE(skeleton.number == 14);
    const auto* body = std::get_if<MonsterBody>(&skeleton.figure);
    REQUIRE(body != nullptr);

    // A single model over the pose of the player, with its textures in the folder of the skills, and the
    // speeds of the walk and of the run of the class of the wizard (section 8.2; section 8.5, which also has
    // the state of each action: idle 4, in the safe zone 1, walk 17, run 26, the two attacks 39 and 40, the
    // shock 230 and the appearance 229).
    REQUIRE(body->characterClass < data.classes.size());
    CHECK(data.classes[body->characterClass].id == "dark-wizard");
    CHECK(body->parts == std::vector<std::string>{"skill/skeleton01"});
    CHECK(body->textures == "skill");
    CHECK(body->states ==
          std::array<std::uint16_t, mu::characters::kBodyStateCount>{4, 1, 17, 26, 39, 40, 230, 229});
}

TEST_CASE(
    "[0006-CA-04] the characters file of the repository has only the actions of the player and the monster "
    "models that some state or monster uses") {
    const CharactersData data = RepositoryData();

    // The rule of ADR 0037: only the numbers of the actions used.
    std::set<std::uint16_t> used;
    for (const auto& characterClass : data.classes) {
        used.insert(characterClass.states.begin(), characterClass.states.end());
    }
    std::set<std::size_t> usedModels;
    for (const auto& monster : data.monsters) {
        if (const auto* body = std::get_if<MonsterBody>(&monster.figure)) {
            used.insert(body->states.begin(), body->states.end());
        } else if (const auto* model = std::get_if<MonsterModelIndex>(&monster.figure)) {
            usedModels.insert(model->index);
        }
    }
    std::set<std::uint16_t> listed;
    for (const auto& action : data.playerActions) {
        listed.insert(action.action);
    }
    CHECK(listed == used);
    CHECK(usedModels.size() == data.monsterModels.size());
}
