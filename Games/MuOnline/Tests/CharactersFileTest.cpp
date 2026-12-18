// The data file of the repository, Games/MuOnline/Data/characters.json (CA-04 of slice 6): it is read whole
// by the reader of the data, it has the counts of the spec of the slice, and each number is the one of the
// tables of the knowledge center that the file cites, entry by entry (the spec of the animations, sections
// 3, 3.1, 3.2, 3.3, 8.5 and 9; the plan of slice 6, "Fontes da central usadas"). The tables below are written
// from those sections apart from the file, so a number typed wrong in either of them fails here.
#include <array>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <string_view>
#include <utility>

#include <doctest/doctest.h>

#include "Mu/Characters/CharactersData.hpp"
#include "Nexum/Animation/FrameAdvance.hpp"

using mu::characters::CharactersData;
using mu::characters::ReadCharactersData;
using mu::characters::SpeedBonus;
using nexum::animation::ClipEnd;

namespace {

// The text of a file, as it is on the disk.
[[nodiscard]] std::string FileText(const char* path) {
    std::ifstream input(path, std::ios::binary);
    REQUIRE_MESSAGE(input.good(), "could not open ", path);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

// The data of the file of the repository, which the reader accepts.
[[nodiscard]] CharactersData RepositoryData() {
    const std::string text = FileText(NEXUM_CHARACTERS_FILE);
    auto data = ReadCharactersData(text);
    INFO("the reason: ", data ? std::string() : data.error().message);
    REQUIRE(data.has_value());
    return std::move(*data);
}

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

} // namespace

TEST_CASE(
    "[0006-CA-04] the characters file of the repository is read whole, with the 16 actions of the player, "
    "the 7 classes and their 18 forms") {
    const CharactersData data = RepositoryData();
    CHECK(data.playerActions.size() == 16);
    CHECK(data.classes.size() == 7);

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
