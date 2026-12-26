#include "Mu/MapTool/ObjectInspector.hpp"

#include <array>
#include <cstddef>
#include <optional>

#include "Mu/Characters/Appearance.hpp"
#include "Mu/MapTool/MapChoice.hpp"
#include "Mu/MapTool/ObjectNames.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Debug/LogLine.hpp"
#include "WrappedLine.hpp"

namespace mu::maptool {

using characters::Appearance;
using characters::FenrirVariant;
using characters::WornItem;
using nexum::debug::LogLine;
using nexum::gridrpg::GridCell;
using world::WorldObject;

namespace {

// The places of the worn items, in the order of characters::WornSlot.
constexpr std::array<const char*, 7> kSlotNames{"Mão esquerda", "Mão direita", "Elmo", "Armadura",
                                                "Calça",        "Luvas",       "Botas"};

// The poses of the appearance, by their numbers (Mu/Characters/Appearance.hpp), or nothing for another one.
[[nodiscard]] const char* PoseName(std::uint8_t pose) noexcept {
    switch (pose) {
    case 0:
        return "em pé";
    case 2:
        return "sentado";
    case 3:
        return "encostado";
    case 4:
        return "pendurado";
    default:
        return nullptr;
    }
}

[[nodiscard]] const char* FenrirText(FenrirVariant variant) noexcept {
    switch (variant) {
    case FenrirVariant::None:
        break;
    case FenrirVariant::Black:
        return ", Fenrir preto";
    case FenrirVariant::Blue:
        return ", Fenrir azul";
    case FenrirVariant::Gold:
        return ", Fenrir dourado";
    }
    return "";
}

// What the object is, with its name.
void DrawIdentity(const WorldObject& object, bool isHero,
                  const nexum::core::Result<characters::CharactersData>& characters) {
    const bool isPlayer = object.kind == world::ObjectKind::Player;
    LogLine line;
    if (isHero) {
        line.Append("Seu personagem: ");
    } else {
        line.Append(isPlayer ? "Jogador: " : "NPC ou monstro: ");
    }
    AppendObjectName(line, object, characters);
    DrawWrapped(line);
    ImGui::Text("Identificador: 0x%04X", static_cast<unsigned>(object.id.value));
    if (isPlayer) {
        return;
    }
    ImGui::Text("Tipo no servidor: %u", static_cast<unsigned>(object.typeNumber));
    if (!characters) {
        ImGui::TextWrapped("Sem os nomes dos monstros: %s", characters.error().message.c_str());
    }
}

// Where the object is now, and where it goes: in the last step, the cell where it is is already that one.
void DrawPlace(const WorldObject& object, const ObjectPlace& place) {
    const int x = place.cell.x;
    const int y = place.cell.y;
    if (const std::optional<GridCell> from = place.cameFrom) {
        ImGui::TextWrapped("Anda da célula (%d, %d) para a (%d, %d)", from->x, from->y, x, y);
    } else if (!place.goal) {
        ImGui::TextWrapped("Parado na célula (%d, %d)", x, y);
    } else if (*place.goal == place.cell) {
        ImGui::TextWrapped("Chegando à célula (%d, %d)", x, y);
    } else {
        ImGui::TextWrapped("Na célula (%d, %d), indo à (%d, %d)", x, y, place.goal->x, place.goal->y);
    }
    ImGui::Text("Direção: %u", static_cast<unsigned>(place.direction.value_or(object.rotation)));
}

// An item that is worn, in one line; nothing for an empty place. Only the items of the hands and of the armor
// have a glow.
void DrawItem(const char* place, const WornItem& item, const char* variant = "") {
    if (!item.present) {
        return;
    }
    LogLine line;
    line.Append(place).Append(": grupo ").AppendNumber(item.group);
    line.Append(", número ").AppendNumber(item.number);
    if (item.glow > 0) {
        line.Append(", brilho ").AppendNumber(item.glow);
    }
    line.Append(item.excellent ? ", excelente" : "").Append(item.ancient ? ", ancient" : "");
    line.Append(variant);
    DrawWrapped(line);
}

void DrawPlayer(const WorldObject& player) {
    const Appearance& look = player.appearance;
    ImGui::Text("Classe no servidor: %u", static_cast<unsigned>(look.characterClass));
    if (const char* const pose = PoseName(look.pose)) {
        ImGui::Text("Pose: %s", pose);
    } else {
        ImGui::Text("Pose: %u", static_cast<unsigned>(look.pose));
    }
    if (look.gameMaster) {
        ImGui::TextUnformatted("Mestre do jogo (GM)");
    }
    if (look.fullAncientSet) {
        ImGui::TextUnformatted("Conjunto ancient completo");
    }
    ImGui::Text("Efeitos à vista: %u", static_cast<unsigned>(player.effectCount));
    for (std::size_t slot = 0; slot < look.worn.size(); ++slot) {
        DrawItem(kSlotNames[slot], look.worn[slot]);
    }
    DrawItem("Asas", look.wings);
    DrawItem("Pet", look.pet, FenrirText(look.fenrir));
}

// The map and the values of the character of the session, which the server gives only of it.
void DrawHero(const world::Hero& hero) {
    ImGui::Text("Mapa no servidor: %u", static_cast<unsigned>(hero.map));
    ImGui::Text("Vida: %u de %u", hero.stats.health, hero.maxima.health);
    ImGui::Text("Mana: %u de %u", hero.stats.mana, hero.maxima.mana);
    ImGui::Text("Escudo (SD): %u de %u", hero.stats.shield, hero.maxima.shield);
    ImGui::Text("Habilidade (AG): %u de %u", hero.stats.ability, hero.maxima.ability);
    ImGui::TextWrapped("Velocidade: %u de ataque, %u de magia", static_cast<unsigned>(hero.stats.attackSpeed),
                       static_cast<unsigned>(hero.stats.magicSpeed));
}

} // namespace

ObjectInspector::ObjectInspector(const ObjectPlaces& places,
                                 const nexum::core::Result<characters::CharactersData>& characters)
    : m_places(&places), m_characters(&characters) {}

void ObjectInspector::Draw(std::uint64_t value) {
    const WorldObject* const object = m_places->World().Find(ObjectOfValue(value));
    if (object == nullptr) {
        ImGui::TextWrapped("O objeto escolhido não está mais na visão.");
        return;
    }
    const world::Hero& hero = m_places->World().HeroState();
    const bool isHero = IsHero(hero, object->id);
    DrawIdentity(*object, isHero, *m_characters);
    DrawPlace(*object, m_places->PlaceOf(*object));
    if (object->kind == world::ObjectKind::Player) {
        DrawPlayer(*object);
    }
    if (isHero) {
        DrawHero(hero);
    }
}

} // namespace mu::maptool
