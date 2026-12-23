#pragma once

// The profiles and languages without a file in the part of the data tables of the report (CA-08 of slice 7):
// the line of each profile and language of the table of the profiles of the plan of slice 7, the minimaps
// aside, in the order of the report, with the path of the profile. Every line is written out here, and not
// built from the patterns of the reader.

#include <algorithm>
#include <array>
#include <cstddef>
#include <initializer_list>
#include <string>
#include <string_view>

namespace muimport::tests {

inline constexpr std::array<std::string_view, 60> kMissingTableLines{
    "  Gate: Gate.bmd\n",
    "  Filter: Local/Filter.bmd\n",
    "  FilterName: Local/FilterName.bmd\n",
    "  ItemAddOption: Local/ItemAddOption.bmd\n",
    "  ItemSetType: Local/ItemSetType.bmd\n",
    "  ItemSetOption, Eng: Local/Eng/ItemSetOption_Eng.bmd\n",
    "  ItemSetOption, Por: Local/Por/ItemSetOption_Por.bmd\n",
    "  ItemSetOption, Spn: Local/Spn/ItemSetOption_Spn.bmd\n",
    "  Mix: Local/Mix.bmd\n",
    "  pet: Local/pet.bmd\n",
    "  NPCDialogue: Local/NPCDialogue.bmd\n",
    "  QuestProgress: Local/QuestProgress.bmd\n",
    "  QuestWords, Eng: Local/Eng/QuestWords_Eng.bmd\n",
    "  QuestWords, Por: Local/Por/QuestWords_Por.bmd\n",
    "  QuestWords, Spn: Local/Spn/QuestWords_Spn.bmd\n",
    "  Quest, Eng: Local/Eng/Quest_Eng.bmd\n",
    "  Quest, Por: Local/Por/Quest_Por.bmd\n",
    "  Quest, Spn: Local/Spn/Quest_Spn.bmd\n",
    "  Skill, Eng: Local/Eng/Skill_Eng.bmd\n",
    "  Skill, Por: Local/Por/Skill_Por.bmd\n",
    "  Skill, Spn: Local/Spn/Skill_Spn.bmd\n",
    "  SocketItem, Eng: Local/Eng/SocketItem_Eng.bmd\n",
    "  SocketItem, Por: Local/Por/SocketItem_Por.bmd\n",
    "  SocketItem, Spn: Local/Spn/SocketItem_Spn.bmd\n",
    "  movereq, Eng: Local/Eng/movereq_Eng.bmd\n",
    "  movereq, Por: Local/Por/movereq_Por.bmd\n",
    "  movereq, Spn: Local/Spn/movereq_Spn.bmd\n",
    "  JewelOfHarmonyOption, Eng: Local/Eng/JewelOfHarmonyOption_Eng.bmd\n",
    "  JewelOfHarmonyOption, Por: Local/Por/JewelOfHarmonyOption_Por.bmd\n",
    "  JewelOfHarmonyOption, Spn: Local/Spn/JewelOfHarmonyOption_Spn.bmd\n",
    "  Slide, Eng: Local/Eng/Slide_Eng.bmd\n",
    "  Slide, Por: Local/Por/Slide_Por.bmd\n",
    "  Slide, Spn: Local/Spn/Slide_Spn.bmd\n",
    "  MasterSkillTreeData: Local/MasterSkillTreeData.bmd\n",
    "  MasterSkillTooltip, Eng: Local/Eng/MasterSkillTooltip_Eng.bmd\n",
    "  credit: Local/credit.bmd\n",
    "  CWScript: World74/CWScript74.cws\n",
    "  Item, Eng: Local/Eng/Item_Eng.bmd\n",
    "  Item, Por: Local/Por/Item_Por.bmd\n",
    "  Item, Spn: Local/Spn/Item_Spn.bmd\n",
    "  BuffEffect, Eng: Local/Eng/BuffEffect_Eng.bmd\n",
    "  BuffEffect, Por: Local/Por/BuffEffect_Por.bmd\n",
    "  BuffEffect, Spn: Local/Spn/BuffEffect_Spn.bmd\n",
    "  Dialog, Eng: Local/Eng/Dialog_Eng.bmd\n",
    "  Dialog, Por: Local/Por/Dialog_Por.bmd\n",
    "  Dialog, Spn: Local/Spn/Dialog_Spn.bmd\n",
    "  Text, Eng: Local/Eng/Text_Eng.bmd\n",
    "  Text, Por: Local/Por/Text_Por.bmd\n",
    "  Text, Spn: Local/Spn/Text_Spn.bmd\n",
    "  ServerList: Local/ServerList.bmd\n",
    "  MonsterSkill: Local/MonsterSkill.bmd\n",
    "  ItemTooltip, Eng: Local/Eng/ItemTooltip_Eng.bmd\n",
    "  ItemTooltip, Por: Local/Por/ItemTooltip_Por.bmd\n",
    "  ItemTooltip, Spn: Local/Spn/ItemTooltip_Spn.bmd\n",
    "  ItemTooltipText, Eng: Local/Eng/ItemTooltipText_Eng.bmd\n",
    "  ItemTooltipText, Por: Local/Por/ItemTooltipText_Por.bmd\n",
    "  ItemTooltipText, Spn: Local/Spn/ItemTooltipText_Spn.bmd\n",
    "  ItemLevelTooltip, Eng: Local/Eng/ItemLevelTooltip_Eng.bmd\n",
    "  ItemLevelTooltip, Por: Local/Por/ItemLevelTooltip_Por.bmd\n",
    "  ItemLevelTooltip, Spn: Local/Spn/ItemLevelTooltip_Spn.bmd\n",
};

// The title of the profiles and languages without a file, with their count, and, when `withLines`, the line
// of each one: all of kMissingTableLines but those of the profiles and languages of `found`, each written as
// the report starts its line, "Gate" or "Skill, Eng".
[[nodiscard]] inline std::string MissingTables(std::initializer_list<std::string_view> found,
                                               bool withLines) {
    std::string lines;
    std::size_t count = 0;
    for (const std::string_view line : kMissingTableLines) {
        const bool isFound = std::ranges::any_of(found, [line](std::string_view label) {
            return line.starts_with("  " + std::string(label) + ": ");
        });
        if (!isFound) {
            lines += line;
            ++count;
        }
    }
    return "The profiles and languages without a file, the minimaps aside: " + std::to_string(count) + "\n" +
           (withLines ? lines : std::string{});
}

} // namespace muimport::tests
