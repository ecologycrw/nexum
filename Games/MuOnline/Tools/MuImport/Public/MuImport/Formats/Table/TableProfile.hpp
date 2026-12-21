#pragma once

// The profiles of the data tables of the original game, as the knowledge center describes them
// (docs/specs/formatos/tabelas-de-dados.md, "Visão geral" and "Formatos antigos", and the finding
// knowledge/formatos/2026-12-01-tabelas-de-dados.md, 2.1, 2.3 and A.4, in the table of the profiles of the
// plan of slice 7): each table is known by its path, relative to the data folder, without case. Many of them
// keep one file for each language, in the folder of the language, Local/<L>, with the same language at the
// end of the name of the file.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace muimport::formats {

// The tables with a profile. The old formats come from the history of the original game, at the paths that
// the knowledge center found; an installation may keep one of them at another path, and then it has no
// profile.
enum class TableProfile : std::uint8_t {
    Gate,
    Filter,
    FilterName,
    ItemAddOption,
    ItemSetType,
    ItemSetOption,
    Mix,
    Pet,
    NpcDialogue,
    QuestProgress,
    QuestWords,
    Quest,
    Skill,
    SocketItem,
    MoveReq,
    JewelOfHarmonyOption,
    Slide,
    MasterSkillTreeData,
    MasterSkillTooltip,
    Minimap,
    Credit,
    // The path of the camera at the login, World74/CWScript74.cws.
    CwScript,
    // The old formats.
    Item,
    BuffEffect,
    Dialog,
    Text,
    ServerList,
    MonsterSkill,
    ItemTooltip,
    ItemTooltipText,
    ItemLevelTooltip,
};

// The languages of the tables of each language.
enum class TableLanguage : std::uint8_t {
    Eng,
    Por,
    Spn,
};

// What the path of a table tells.
struct TableIdentity {
    TableProfile profile = TableProfile::Gate;
    // The language of a table of each language; nothing for a table that serves every language.
    std::optional<TableLanguage> language;

    friend bool operator==(const TableIdentity&, const TableIdentity&) = default;
};

// The table at `path`, relative to the data folder, in UTF-8, with "/" between its parts, without case: the
// path of its profile, with the name of the language in the place of <L>, the same in the folder and in the
// name of the file, and, for a minimap, Local/<L>/Minimap/Minimap_World<N>_<L>.bmd, any number N as the game
// writes one (decimal digits, the first one not 0 unless N is 0). MasterSkillTooltip exists only in Eng.
// Nothing for a path of no profile, also for a table of a language whose file has another language in its
// name than its folder.
[[nodiscard]] std::optional<TableIdentity> TableIdentityOf(std::string_view path);

// Every profile in each of its languages, in the order of TableProfile and then of TableLanguage: once
// without a language for a table that serves every language, once in Eng, Por and Spn for a table of each
// language, and only in Eng for MasterSkillTooltip.
[[nodiscard]] std::vector<TableIdentity> TableIdentities();

// The path of the profile of `identity`, one of TableIdentities, with the name of its language in the place
// of <L>: "Gate.bmd", "Local/Por/Skill_Por.bmd". The path of a minimap keeps <N> in the place of its number.
[[nodiscard]] std::string TableIdentityPath(const TableIdentity& identity);

// The name of a profile as the knowledge center writes it: "Gate", "NPCDialogue", "pet", "movereq"...
[[nodiscard]] std::string_view TableProfileName(TableProfile profile) noexcept;

// "Eng", "Por" or "Spn".
[[nodiscard]] std::string_view TableLanguageName(TableLanguage language) noexcept;

} // namespace muimport::formats
