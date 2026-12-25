#include "Mu/MapTool/ObjectNames.hpp"

#include <algorithm>
#include <cstddef>
#include <string_view>

#include "Nexum/Core/Utf8.hpp"

namespace mu::maptool {

namespace {

constexpr std::string_view kBadCharacter = "?";
// The control characters of ASCII: those before the space, and the last one.
constexpr char32_t kFirstShown = 0x20;
constexpr char32_t kDelete = 0x7F;

} // namespace

void AppendPlayerName(nexum::debug::LogLine& line, const world::ObjectName& name) noexcept {
    if (name.Empty()) {
        line.Append("sem nome");
        return;
    }
    const std::string_view text = name.View();
    for (std::size_t at = 0; at < text.size();) {
        const nexum::core::Utf8Character character = nexum::core::Utf8CharacterAt(text, at);
        const bool shown = character.number >= kFirstShown && character.number != kDelete;
        line.Append(shown ? text.substr(at, character.length) : kBadCharacter);
        // Where no character starts, only that byte is bad: the next one may start one.
        at += std::max<std::size_t>(character.length, 1);
    }
}

void AppendObjectName(nexum::debug::LogLine& line, const world::WorldObject& object,
                      const nexum::core::Result<characters::CharactersData>& characters) noexcept {
    if (object.kind == world::ObjectKind::Player) {
        AppendPlayerName(line, object.name);
        return;
    }
    if (characters) {
        const auto monster =
            std::ranges::find(characters->monsters, object.typeNumber, &characters::Monster::number);
        if (monster != characters->monsters.end()) {
            line.Append(monster->name);
            return;
        }
    }
    line.Append("tipo ").AppendNumber(object.typeNumber);
}

} // namespace mu::maptool
