// The paths of the data tables (CA-07 of slice 7), from the table of the profiles of the plan of slice 7,
// which comes from docs/specs/formatos/tabelas-de-dados.md of the knowledge center ("Visão geral" and
// "Formatos antigos") and its finding knowledge/formatos/2026-12-01-tabelas-de-dados.md (2.1, 2.3 and A.4):
// each table of fixed size, in each language, known without case, and the paths that are not those of a
// profile. Every path is written out here, and not built from the patterns of the reader. And every profile
// in each of its languages, with the path of the profile, for the profiles without a file of the report
// (CA-08).
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <doctest/doctest.h>

#include "MuImport/Formats/Table/TableProfile.hpp"

namespace {

using muimport::formats::TableIdentity;
using muimport::formats::TableIdentityOf;
using muimport::formats::TableLanguage;
using muimport::formats::TableLanguageName;
using muimport::formats::TableProfile;
using muimport::formats::TableProfileName;

struct KnownPath {
    std::string_view path;
    TableProfile profile;
    std::optional<TableLanguage> language;
};

void CheckKnown(const KnownPath& known) {
    CAPTURE(known.path);
    const std::optional<TableIdentity> identity = TableIdentityOf(known.path);
    REQUIRE(identity.has_value());
    CHECK(identity->profile == known.profile);
    CHECK(identity->language == known.language);
}

void CheckUnknown(std::string_view path) {
    CAPTURE(path);
    CHECK_FALSE(TableIdentityOf(path).has_value());
}

constexpr TableLanguage kEng = TableLanguage::Eng;
constexpr TableLanguage kPor = TableLanguage::Por;
constexpr TableLanguage kSpn = TableLanguage::Spn;

TEST_CASE("[0007-CA-07] each table of fixed size that serves every language is known by its path") {
    for (const KnownPath& known : {
             KnownPath{"Gate.bmd", TableProfile::Gate, std::nullopt},
             KnownPath{"Local/Filter.bmd", TableProfile::Filter, std::nullopt},
             KnownPath{"Local/FilterName.bmd", TableProfile::FilterName, std::nullopt},
             KnownPath{"Local/ItemAddOption.bmd", TableProfile::ItemAddOption, std::nullopt},
             KnownPath{"Local/ItemSetType.bmd", TableProfile::ItemSetType, std::nullopt},
             KnownPath{"Local/NPCDialogue.bmd", TableProfile::NpcDialogue, std::nullopt},
             KnownPath{"Local/QuestProgress.bmd", TableProfile::QuestProgress, std::nullopt},
             KnownPath{"Local/MasterSkillTreeData.bmd", TableProfile::MasterSkillTreeData, std::nullopt},
             KnownPath{"Local/credit.bmd", TableProfile::Credit, std::nullopt},
         }) {
        CheckKnown(known);
    }
}

TEST_CASE("[0007-CA-07] each table of fixed size of a language is known by its path, in Eng, Por and Spn") {
    for (const KnownPath& known : {
             KnownPath{"Local/Eng/ItemSetOption_Eng.bmd", TableProfile::ItemSetOption, kEng},
             KnownPath{"Local/Por/ItemSetOption_Por.bmd", TableProfile::ItemSetOption, kPor},
             KnownPath{"Local/Spn/ItemSetOption_Spn.bmd", TableProfile::ItemSetOption, kSpn},
             KnownPath{"Local/Eng/Quest_Eng.bmd", TableProfile::Quest, kEng},
             KnownPath{"Local/Por/Quest_Por.bmd", TableProfile::Quest, kPor},
             KnownPath{"Local/Spn/Quest_Spn.bmd", TableProfile::Quest, kSpn},
             KnownPath{"Local/Eng/Skill_Eng.bmd", TableProfile::Skill, kEng},
             KnownPath{"Local/Por/Skill_Por.bmd", TableProfile::Skill, kPor},
             KnownPath{"Local/Spn/Skill_Spn.bmd", TableProfile::Skill, kSpn},
             KnownPath{"Local/Eng/SocketItem_Eng.bmd", TableProfile::SocketItem, kEng},
             KnownPath{"Local/Por/SocketItem_Por.bmd", TableProfile::SocketItem, kPor},
             KnownPath{"Local/Spn/SocketItem_Spn.bmd", TableProfile::SocketItem, kSpn},
             KnownPath{"Local/Eng/JewelOfHarmonyOption_Eng.bmd", TableProfile::JewelOfHarmonyOption, kEng},
             KnownPath{"Local/Por/JewelOfHarmonyOption_Por.bmd", TableProfile::JewelOfHarmonyOption, kPor},
             KnownPath{"Local/Spn/JewelOfHarmonyOption_Spn.bmd", TableProfile::JewelOfHarmonyOption, kSpn},
             KnownPath{"Local/Eng/Slide_Eng.bmd", TableProfile::Slide, kEng},
             KnownPath{"Local/Por/Slide_Por.bmd", TableProfile::Slide, kPor},
             KnownPath{"Local/Spn/Slide_Spn.bmd", TableProfile::Slide, kSpn},
             KnownPath{"Local/Eng/MasterSkillTooltip_eng.bmd", TableProfile::MasterSkillTooltip, kEng},
             KnownPath{"Local/Eng/Minimap/Minimap_World1_Eng.bmd", TableProfile::Minimap, kEng},
             KnownPath{"Local/Por/Minimap/Minimap_World34_Por.bmd", TableProfile::Minimap, kPor},
             KnownPath{"Local/Spn/Minimap/Minimap_World100_Spn.bmd", TableProfile::Minimap, kSpn},
         }) {
        CheckKnown(known);
    }
}

TEST_CASE("[0007-CA-07] each old format of fixed size is known by its path, in Eng, Por and Spn") {
    for (const KnownPath& known : {
             KnownPath{"Local/Eng/Item_Eng.bmd", TableProfile::Item, kEng},
             KnownPath{"Local/Por/Item_Por.bmd", TableProfile::Item, kPor},
             KnownPath{"Local/Spn/Item_Spn.bmd", TableProfile::Item, kSpn},
             KnownPath{"Local/Eng/Dialog_Eng.bmd", TableProfile::Dialog, kEng},
             KnownPath{"Local/Por/Dialog_Por.bmd", TableProfile::Dialog, kPor},
             KnownPath{"Local/Spn/Dialog_Spn.bmd", TableProfile::Dialog, kSpn},
             KnownPath{"Local/Eng/ItemTooltip_Eng.bmd", TableProfile::ItemTooltip, kEng},
             KnownPath{"Local/Por/ItemTooltip_Por.bmd", TableProfile::ItemTooltip, kPor},
             KnownPath{"Local/Spn/ItemTooltip_Spn.bmd", TableProfile::ItemTooltip, kSpn},
             KnownPath{"Local/Eng/ItemTooltipText_Eng.bmd", TableProfile::ItemTooltipText, kEng},
             KnownPath{"Local/Por/ItemTooltipText_Por.bmd", TableProfile::ItemTooltipText, kPor},
             KnownPath{"Local/Spn/ItemTooltipText_Spn.bmd", TableProfile::ItemTooltipText, kSpn},
             KnownPath{"Local/Eng/ItemLevelTooltip_Eng.bmd", TableProfile::ItemLevelTooltip, kEng},
             KnownPath{"Local/Por/ItemLevelTooltip_Por.bmd", TableProfile::ItemLevelTooltip, kPor},
             KnownPath{"Local/Spn/ItemLevelTooltip_Spn.bmd", TableProfile::ItemLevelTooltip, kSpn},
         }) {
        CheckKnown(known);
    }
}

TEST_CASE("[0007-CA-07] the path of a table is known without case") {
    for (const KnownPath& known : {
             KnownPath{"GATE.BMD", TableProfile::Gate, std::nullopt},
             KnownPath{"gate.bmd", TableProfile::Gate, std::nullopt},
             KnownPath{"LOCAL/NPCDIALOGUE.BMD", TableProfile::NpcDialogue, std::nullopt},
             KnownPath{"local/Credit.BMD", TableProfile::Credit, std::nullopt},
             KnownPath{"local/eng/skill_eng.bmd", TableProfile::Skill, kEng},
             KnownPath{"LOCAL/POR/SKILL_POR.BMD", TableProfile::Skill, kPor},
             KnownPath{"Local/SPN/Item_spn.bmd", TableProfile::Item, kSpn},
             KnownPath{"LOCAL/ENG/MASTERSKILLTOOLTIP_ENG.BMD", TableProfile::MasterSkillTooltip, kEng},
             KnownPath{"lOcAl/SpN/MiniMap/minimap_WORLD34_spn.bmd", TableProfile::Minimap, kSpn},
         }) {
        CheckKnown(known);
    }
}

TEST_CASE("[0007-CA-07] a table of a language has the language of its folder in its name") {
    CheckUnknown("Local/Por/Skill_Eng.bmd");
    CheckUnknown("Local/Eng/Item_Spn.bmd");
    CheckUnknown("Local/Spn/Minimap/Minimap_World1_Por.bmd");
    // Only the three languages of the profiles.
    CheckUnknown("Local/Kor/Skill_Kor.bmd");
    CheckUnknown("Local/Skill.bmd");
    CheckUnknown("Local/Eng/Skill.bmd");
    // MasterSkillTooltip exists only in Eng.
    CheckUnknown("Local/Por/MasterSkillTooltip_Por.bmd");
    CheckUnknown("Local/Spn/MasterSkillTooltip_spn.bmd");
}

TEST_CASE("[0007-CA-07] the number of a minimap is written as the game writes a number") {
    CheckKnown({"Local/Eng/Minimap/Minimap_World0_Eng.bmd", TableProfile::Minimap, kEng});
    CheckKnown({"Local/Eng/Minimap/Minimap_World10_Eng.bmd", TableProfile::Minimap, kEng});
    CheckUnknown("Local/Eng/Minimap/Minimap_World01_Eng.bmd");
    CheckUnknown("Local/Eng/Minimap/Minimap_World00_Eng.bmd");
    CheckUnknown("Local/Eng/Minimap/Minimap_World_Eng.bmd");
    CheckUnknown("Local/Eng/Minimap/Minimap_WorldX_Eng.bmd");
    CheckUnknown("Local/Eng/Minimap/Minimap_World1a_Eng.bmd");
    CheckUnknown("Local/Eng/Minimap/Minimap_World-1_Eng.bmd");
    // The minimap is in a folder of its own.
    CheckUnknown("Local/Eng/Minimap_World1_Eng.bmd");
}

TEST_CASE("[0007-CA-07] a path that is not the one of a profile has no profile") {
    // In another folder.
    CheckUnknown("Local/Gate.bmd");
    CheckUnknown("Data/Gate.bmd");
    CheckUnknown("Filter.bmd");
    CheckUnknown("Local/Eng/Filter.bmd");
    CheckUnknown("World1/Local/credit.bmd");
    CheckUnknown("Local/Eng/Eng/Skill_Eng.bmd");
    // With more or fewer letters.
    CheckUnknown("Gate.bmd.bak");
    CheckUnknown("Gate.bm");
    CheckUnknown("AGate.bmd");
    CheckUnknown("Local/Eng/Skill_Eng.bmd/Skill_Eng.bmd");
    CheckUnknown("Local/Eng/Items_Eng.bmd");
    CheckUnknown("");
    // A model.
    CheckUnknown("Player/Player.bmd");
}

TEST_CASE("[0007-CA-07] each table with quantities is known by its path, in Eng, Por and Spn") {
    for (const KnownPath& known : {
             KnownPath{"Local/Mix.bmd", TableProfile::Mix, std::nullopt},
             KnownPath{"Local/pet.bmd", TableProfile::Pet, std::nullopt},
             KnownPath{"Local/Eng/QuestWords_Eng.bmd", TableProfile::QuestWords, kEng},
             KnownPath{"Local/Por/QuestWords_Por.bmd", TableProfile::QuestWords, kPor},
             KnownPath{"Local/Spn/QuestWords_Spn.bmd", TableProfile::QuestWords, kSpn},
             KnownPath{"Local/Eng/movereq_Eng.bmd", TableProfile::MoveReq, kEng},
             KnownPath{"Local/Por/movereq_Por.bmd", TableProfile::MoveReq, kPor},
             KnownPath{"Local/Spn/movereq_Spn.bmd", TableProfile::MoveReq, kSpn},
             KnownPath{"World74/CWScript74.cws", TableProfile::CwScript, std::nullopt},
             KnownPath{"Local/Eng/BuffEffect_Eng.bmd", TableProfile::BuffEffect, kEng},
             KnownPath{"Local/Por/BuffEffect_Por.bmd", TableProfile::BuffEffect, kPor},
             KnownPath{"Local/Spn/BuffEffect_Spn.bmd", TableProfile::BuffEffect, kSpn},
             KnownPath{"Local/Eng/Text_Eng.bmd", TableProfile::Text, kEng},
             KnownPath{"Local/Por/Text_Por.bmd", TableProfile::Text, kPor},
             KnownPath{"Local/Spn/Text_Spn.bmd", TableProfile::Text, kSpn},
             KnownPath{"Local/ServerList.bmd", TableProfile::ServerList, std::nullopt},
             KnownPath{"Local/MonsterSkill.bmd", TableProfile::MonsterSkill, std::nullopt},
             // Without case, as the files of the finding are written.
             KnownPath{"Local/mix.bmd", TableProfile::Mix, std::nullopt},
             KnownPath{"Local/Eng/MoveReq_eng.bmd", TableProfile::MoveReq, kEng},
             KnownPath{"Local/Eng/QuestWords_eng.bmd", TableProfile::QuestWords, kEng},
             KnownPath{"Local/Eng/text_eng.bmd", TableProfile::Text, kEng},
             KnownPath{"world74/cwscript74.CWS", TableProfile::CwScript, std::nullopt},
         }) {
        CheckKnown(known);
    }
}

TEST_CASE("[0007-CA-07] a table with quantities at another path has no profile") {
    // The camera path of the map 78, which the game does not read.
    CheckUnknown("World78/CWScript78.cws");
    CheckUnknown("World74/CWScript78.cws");
    CheckUnknown("World78/CWScript74.cws");
    CheckUnknown("CWScript74.cws");
    // The copies in the folder Local, which no reader opens.
    CheckUnknown("Local/Movereq.bmd");
    CheckUnknown("Local/QuestWords.bmd");
    // The tables of every language are not in the folder of a language, and the others are.
    CheckUnknown("Local/Eng/Mix.bmd");
    CheckUnknown("Local/Eng/pet.bmd");
    CheckUnknown("Mix.bmd");
    CheckUnknown("Local/Eng/MonsterSkill.bmd");
    CheckUnknown("Local/Eng/ServerList.bmd");
    CheckUnknown("Local/BuffEffect.bmd");
    CheckUnknown("Local/Text.bmd");
    CheckUnknown("Local/Por/Text_Eng.bmd");
    // Other tables of the finding, with no profile.
    CheckUnknown("Local/PetData.bmd");
    CheckUnknown("Local/MapCharacters.bmd");
}

// It serves CA-07 and CA-08: the report names each profile and each language, as the knowledge center writes
// them.
TEST_CASE("each profile and each language has its name") {
    CHECK(TableProfileName(TableProfile::Gate) == "Gate");
    CHECK(TableProfileName(TableProfile::Filter) == "Filter");
    CHECK(TableProfileName(TableProfile::FilterName) == "FilterName");
    CHECK(TableProfileName(TableProfile::ItemAddOption) == "ItemAddOption");
    CHECK(TableProfileName(TableProfile::ItemSetType) == "ItemSetType");
    CHECK(TableProfileName(TableProfile::ItemSetOption) == "ItemSetOption");
    CHECK(TableProfileName(TableProfile::Mix) == "Mix");
    CHECK(TableProfileName(TableProfile::Pet) == "pet");
    CHECK(TableProfileName(TableProfile::NpcDialogue) == "NPCDialogue");
    CHECK(TableProfileName(TableProfile::QuestProgress) == "QuestProgress");
    CHECK(TableProfileName(TableProfile::QuestWords) == "QuestWords");
    CHECK(TableProfileName(TableProfile::Quest) == "Quest");
    CHECK(TableProfileName(TableProfile::Skill) == "Skill");
    CHECK(TableProfileName(TableProfile::SocketItem) == "SocketItem");
    CHECK(TableProfileName(TableProfile::MoveReq) == "movereq");
    CHECK(TableProfileName(TableProfile::JewelOfHarmonyOption) == "JewelOfHarmonyOption");
    CHECK(TableProfileName(TableProfile::Slide) == "Slide");
    CHECK(TableProfileName(TableProfile::MasterSkillTreeData) == "MasterSkillTreeData");
    CHECK(TableProfileName(TableProfile::MasterSkillTooltip) == "MasterSkillTooltip");
    CHECK(TableProfileName(TableProfile::Minimap) == "Minimap");
    CHECK(TableProfileName(TableProfile::Credit) == "credit");
    CHECK(TableProfileName(TableProfile::CwScript) == "CWScript");
    CHECK(TableProfileName(TableProfile::Item) == "Item");
    CHECK(TableProfileName(TableProfile::BuffEffect) == "BuffEffect");
    CHECK(TableProfileName(TableProfile::Dialog) == "Dialog");
    CHECK(TableProfileName(TableProfile::Text) == "Text");
    CHECK(TableProfileName(TableProfile::ServerList) == "ServerList");
    CHECK(TableProfileName(TableProfile::MonsterSkill) == "MonsterSkill");
    CHECK(TableProfileName(TableProfile::ItemTooltip) == "ItemTooltip");
    CHECK(TableProfileName(TableProfile::ItemTooltipText) == "ItemTooltipText");
    CHECK(TableProfileName(TableProfile::ItemLevelTooltip) == "ItemLevelTooltip");

    CHECK(TableLanguageName(TableLanguage::Eng) == "Eng");
    CHECK(TableLanguageName(TableLanguage::Por) == "Por");
    CHECK(TableLanguageName(TableLanguage::Spn) == "Spn");
}

TEST_CASE(
    "[0007-CA-08] every profile is listed once in each of its languages, in order, with the path of the "
    "profile") {
    using muimport::formats::TableIdentities;
    using muimport::formats::TableIdentityPath;
    const std::vector<TableIdentity> identities = TableIdentities();
    // 14 profiles without a language, 16 in Eng, Por and Spn, and MasterSkillTooltip only in Eng.
    REQUIRE(identities.size() == 63);
    CHECK(identities.front() == TableIdentity{.profile = TableProfile::Gate, .language = std::nullopt});
    CHECK(identities.back() == TableIdentity{.profile = TableProfile::ItemLevelTooltip, .language = kSpn});
    for (std::size_t at = 1; at < identities.size(); ++at) {
        CAPTURE(at);
        const TableIdentity& before = identities[at - 1];
        const TableIdentity& after = identities[at];
        // By profile, and then by language, each one once.
        CHECK((before.profile < after.profile ||
               (before.profile == after.profile && before.language < after.language)));
    }
    const auto languagesOf = [&identities](TableProfile profile) {
        std::vector<std::optional<TableLanguage>> languages;
        for (const TableIdentity& identity : identities) {
            if (identity.profile == profile) {
                languages.push_back(identity.language);
            }
        }
        return languages;
    };
    using Languages = std::vector<std::optional<TableLanguage>>;
    CHECK(languagesOf(TableProfile::Gate) == Languages{std::nullopt});
    CHECK(languagesOf(TableProfile::CwScript) == Languages{std::nullopt});
    CHECK(languagesOf(TableProfile::Skill) == Languages{kEng, kPor, kSpn});
    CHECK(languagesOf(TableProfile::Minimap) == Languages{kEng, kPor, kSpn});
    CHECK(languagesOf(TableProfile::MasterSkillTooltip) == Languages{kEng});

    CHECK(TableIdentityPath({.profile = TableProfile::Gate, .language = std::nullopt}) == "Gate.bmd");
    CHECK(TableIdentityPath({.profile = TableProfile::ItemSetOption, .language = kPor}) ==
          "Local/Por/ItemSetOption_Por.bmd");
    CHECK(TableIdentityPath({.profile = TableProfile::MasterSkillTooltip, .language = kEng}) ==
          "Local/Eng/MasterSkillTooltip_Eng.bmd");
    CHECK(TableIdentityPath({.profile = TableProfile::CwScript, .language = std::nullopt}) ==
          "World74/CWScript74.cws");
    CHECK(TableIdentityPath({.profile = TableProfile::Minimap, .language = kSpn}) ==
          "Local/Spn/Minimap/Minimap_World<N>_Spn.bmd");
    // The path of each one is known as it again, but the one of a minimap, which keeps <N>.
    for (const TableIdentity& identity : identities) {
        const std::string path = TableIdentityPath(identity);
        CAPTURE(path);
        if (identity.profile == TableProfile::Minimap) {
            CHECK_FALSE(TableIdentityOf(path).has_value());
        } else {
            CHECK(TableIdentityOf(path) == identity);
        }
    }
}

} // namespace
