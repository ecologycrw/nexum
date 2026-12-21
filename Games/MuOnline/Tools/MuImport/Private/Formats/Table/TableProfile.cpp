// The paths of the data tables of the original game, as the knowledge center describes them
// (docs/specs/formatos/tabelas-de-dados.md, "Visão geral" and "Formatos antigos", and the finding
// knowledge/formatos/2026-12-01-tabelas-de-dados.md, 2.1, 2.3 and A.4, in the table of the profiles of the
// plan of slice 7).

#include "MuImport/Formats/Table/TableProfile.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "Nexum/Core/Assert.hpp"

namespace muimport::formats {

namespace {

// The languages that the path of a profile takes in the place of <L>.
enum class PathLanguages : std::uint8_t {
    // The path has no <L>.
    None,
    Every,
    EngOnly,
};

struct ProfilePath {
    TableProfile profile;
    std::string_view name;
    // The path, with <L> for the name of the language and <N> for a number.
    std::string_view path;
    PathLanguages languages;
};

constexpr std::array<ProfilePath, 31> kProfilePaths{{
    {.profile = TableProfile::Gate, .name = "Gate", .path = "Gate.bmd", .languages = PathLanguages::None},
    {.profile = TableProfile::Filter,
     .name = "Filter",
     .path = "Local/Filter.bmd",
     .languages = PathLanguages::None},
    {.profile = TableProfile::FilterName,
     .name = "FilterName",
     .path = "Local/FilterName.bmd",
     .languages = PathLanguages::None},
    {.profile = TableProfile::ItemAddOption,
     .name = "ItemAddOption",
     .path = "Local/ItemAddOption.bmd",
     .languages = PathLanguages::None},
    {.profile = TableProfile::ItemSetType,
     .name = "ItemSetType",
     .path = "Local/ItemSetType.bmd",
     .languages = PathLanguages::None},
    {.profile = TableProfile::ItemSetOption,
     .name = "ItemSetOption",
     .path = "Local/<L>/ItemSetOption_<L>.bmd",
     .languages = PathLanguages::Every},
    {.profile = TableProfile::Mix, .name = "Mix", .path = "Local/Mix.bmd", .languages = PathLanguages::None},
    {.profile = TableProfile::Pet, .name = "pet", .path = "Local/pet.bmd", .languages = PathLanguages::None},
    {.profile = TableProfile::NpcDialogue,
     .name = "NPCDialogue",
     .path = "Local/NPCDialogue.bmd",
     .languages = PathLanguages::None},
    {.profile = TableProfile::QuestProgress,
     .name = "QuestProgress",
     .path = "Local/QuestProgress.bmd",
     .languages = PathLanguages::None},
    {.profile = TableProfile::QuestWords,
     .name = "QuestWords",
     .path = "Local/<L>/QuestWords_<L>.bmd",
     .languages = PathLanguages::Every},
    {.profile = TableProfile::Quest,
     .name = "Quest",
     .path = "Local/<L>/Quest_<L>.bmd",
     .languages = PathLanguages::Every},
    {.profile = TableProfile::Skill,
     .name = "Skill",
     .path = "Local/<L>/Skill_<L>.bmd",
     .languages = PathLanguages::Every},
    {.profile = TableProfile::SocketItem,
     .name = "SocketItem",
     .path = "Local/<L>/SocketItem_<L>.bmd",
     .languages = PathLanguages::Every},
    {.profile = TableProfile::MoveReq,
     .name = "movereq",
     .path = "Local/<L>/movereq_<L>.bmd",
     .languages = PathLanguages::Every},
    {.profile = TableProfile::JewelOfHarmonyOption,
     .name = "JewelOfHarmonyOption",
     .path = "Local/<L>/JewelOfHarmonyOption_<L>.bmd",
     .languages = PathLanguages::Every},
    {.profile = TableProfile::Slide,
     .name = "Slide",
     .path = "Local/<L>/Slide_<L>.bmd",
     .languages = PathLanguages::Every},
    {.profile = TableProfile::MasterSkillTreeData,
     .name = "MasterSkillTreeData",
     .path = "Local/MasterSkillTreeData.bmd",
     .languages = PathLanguages::None},
    // Local/Eng/MasterSkillTooltip_eng.bmd: only one language, and the case does not count.
    {.profile = TableProfile::MasterSkillTooltip,
     .name = "MasterSkillTooltip",
     .path = "Local/<L>/MasterSkillTooltip_<L>.bmd",
     .languages = PathLanguages::EngOnly},
    {.profile = TableProfile::Minimap,
     .name = "Minimap",
     .path = "Local/<L>/Minimap/Minimap_World<N>_<L>.bmd",
     .languages = PathLanguages::Every},
    {.profile = TableProfile::Credit,
     .name = "credit",
     .path = "Local/credit.bmd",
     .languages = PathLanguages::None},
    // Only the path of the map 74: the one of the map 78 is not read by the game.
    {.profile = TableProfile::CwScript,
     .name = "CWScript",
     .path = "World74/CWScript74.cws",
     .languages = PathLanguages::None},
    {.profile = TableProfile::Item,
     .name = "Item",
     .path = "Local/<L>/Item_<L>.bmd",
     .languages = PathLanguages::Every},
    {.profile = TableProfile::BuffEffect,
     .name = "BuffEffect",
     .path = "Local/<L>/BuffEffect_<L>.bmd",
     .languages = PathLanguages::Every},
    {.profile = TableProfile::Dialog,
     .name = "Dialog",
     .path = "Local/<L>/Dialog_<L>.bmd",
     .languages = PathLanguages::Every},
    {.profile = TableProfile::Text,
     .name = "Text",
     .path = "Local/<L>/Text_<L>.bmd",
     .languages = PathLanguages::Every},
    {.profile = TableProfile::ServerList,
     .name = "ServerList",
     .path = "Local/ServerList.bmd",
     .languages = PathLanguages::None},
    {.profile = TableProfile::MonsterSkill,
     .name = "MonsterSkill",
     .path = "Local/MonsterSkill.bmd",
     .languages = PathLanguages::None},
    {.profile = TableProfile::ItemTooltip,
     .name = "ItemTooltip",
     .path = "Local/<L>/ItemTooltip_<L>.bmd",
     .languages = PathLanguages::Every},
    {.profile = TableProfile::ItemTooltipText,
     .name = "ItemTooltipText",
     .path = "Local/<L>/ItemTooltipText_<L>.bmd",
     .languages = PathLanguages::Every},
    {.profile = TableProfile::ItemLevelTooltip,
     .name = "ItemLevelTooltip",
     .path = "Local/<L>/ItemLevelTooltip_<L>.bmd",
     .languages = PathLanguages::Every},
}};

// The paths are in the order of TableProfile, which TableIdentities keeps.
static_assert([] {
    for (std::size_t index = 0; index < kProfilePaths.size(); ++index) {
        if (static_cast<std::size_t>(kProfilePaths[index].profile) != index) {
            return false;
        }
    }
    return true;
}());

constexpr std::array<TableLanguage, 3> kLanguages{TableLanguage::Eng, TableLanguage::Por, TableLanguage::Spn};
constexpr std::array<std::string_view, 3> kLanguageNames{"Eng", "Por", "Spn"};

constexpr std::string_view kLanguagePlace = "<L>";
constexpr std::string_view kNumberPlace = "<N>";

[[nodiscard]] char SmallAsciiLetter(char letter) noexcept {
    return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter;
}

[[nodiscard]] bool IsDigit(char letter) noexcept {
    return letter >= '0' && letter <= '9';
}

// Whether `path` has `text` at `at`, without case.
[[nodiscard]] bool HasTextAt(std::string_view path, std::size_t at, std::string_view text) noexcept {
    if (path.size() - at < text.size()) {
        return false;
    }
    return std::ranges::equal(path.substr(at, text.size()), text, {}, SmallAsciiLetter, SmallAsciiLetter);
}

// The letters of the number at `at` of `path`, as the game writes a number: "0", or decimal digits whose
// first one is not 0. 0 when there is no such number there.
[[nodiscard]] std::size_t NumberLengthAt(std::string_view path, std::size_t at) noexcept {
    std::size_t end = at;
    while (end < path.size() && IsDigit(path[end])) {
        ++end;
    }
    const std::size_t length = end - at;
    if (length > 1 && path[at] == '0') {
        return 0;
    }
    return length;
}

// How many letters of `path`, from `at`, the start of `pattern` takes: the name of the language for <L>, a
// number for <N>, or the first letter of `pattern`, without case. 0 when they do not match. Removes that
// start from `pattern`.
[[nodiscard]] std::size_t MatchStart(std::string_view path, std::size_t at, std::string_view& pattern,
                                     std::string_view language) noexcept {
    if (pattern.starts_with(kLanguagePlace)) {
        pattern.remove_prefix(kLanguagePlace.size());
        return HasTextAt(path, at, language) ? language.size() : 0;
    }
    if (pattern.starts_with(kNumberPlace)) {
        pattern.remove_prefix(kNumberPlace.size());
        return NumberLengthAt(path, at);
    }
    const std::string_view letter = pattern.substr(0, 1);
    pattern.remove_prefix(1);
    return HasTextAt(path, at, letter) ? 1 : 0;
}

// Whether `path` is `pattern` without case, with `language` in the place of each <L> and a number in the
// place of <N>.
[[nodiscard]] bool MatchesPath(std::string_view path, std::string_view pattern, std::string_view language) {
    std::size_t at = 0;
    while (!pattern.empty()) {
        const std::size_t length = MatchStart(path, at, pattern, language);
        if (length == 0) {
            return false;
        }
        at += length;
    }
    return at == path.size();
}

[[nodiscard]] bool TakesLanguage(PathLanguages languages, TableLanguage language) noexcept {
    return languages == PathLanguages::Every ||
           (languages == PathLanguages::EngOnly && language == TableLanguage::Eng);
}

[[nodiscard]] std::optional<TableIdentity> IdentityOf(std::string_view path, const ProfilePath& profile) {
    if (profile.languages == PathLanguages::None) {
        if (!MatchesPath(path, profile.path, {})) {
            return std::nullopt;
        }
        return TableIdentity{.profile = profile.profile, .language = std::nullopt};
    }
    for (const TableLanguage language : kLanguages) {
        if (TakesLanguage(profile.languages, language) &&
            MatchesPath(path, profile.path, TableLanguageName(language))) {
            return TableIdentity{.profile = profile.profile, .language = language};
        }
    }
    return std::nullopt;
}

[[nodiscard]] const ProfilePath& ProfilePathOf(TableProfile profile) noexcept {
    const auto found = std::ranges::find(kProfilePaths, profile, &ProfilePath::profile);
    NEXUM_ASSERT(found != kProfilePaths.end());
    return *found;
}

} // namespace

std::optional<TableIdentity> TableIdentityOf(std::string_view path) {
    for (const ProfilePath& profile : kProfilePaths) {
        if (std::optional<TableIdentity> identity = IdentityOf(path, profile)) {
            return identity;
        }
    }
    return std::nullopt;
}

std::vector<TableIdentity> TableIdentities() {
    std::vector<TableIdentity> identities;
    for (const ProfilePath& profile : kProfilePaths) {
        if (profile.languages == PathLanguages::None) {
            identities.push_back(TableIdentity{.profile = profile.profile, .language = std::nullopt});
            continue;
        }
        for (const TableLanguage language : kLanguages) {
            if (TakesLanguage(profile.languages, language)) {
                identities.push_back(TableIdentity{.profile = profile.profile, .language = language});
            }
        }
    }
    return identities;
}

std::string TableIdentityPath(const TableIdentity& identity) {
    const ProfilePath& profile = ProfilePathOf(identity.profile);
    NEXUM_ASSERT(identity.language.has_value() == (profile.languages != PathLanguages::None));
    std::string path(profile.path);
    if (!identity.language) {
        return path;
    }
    NEXUM_ASSERT(TakesLanguage(profile.languages, *identity.language));
    const std::string_view language = TableLanguageName(*identity.language);
    for (std::size_t at = path.find(kLanguagePlace); at != std::string::npos;
         at = path.find(kLanguagePlace, at + language.size())) {
        path.replace(at, kLanguagePlace.size(), language);
    }
    return path;
}

std::string_view TableProfileName(TableProfile profile) noexcept {
    return ProfilePathOf(profile).name;
}

std::string_view TableLanguageName(TableLanguage language) noexcept {
    const auto index = static_cast<std::size_t>(language);
    NEXUM_ASSERT(index < kLanguageNames.size());
    return kLanguageNames[index];
}

} // namespace muimport::formats
