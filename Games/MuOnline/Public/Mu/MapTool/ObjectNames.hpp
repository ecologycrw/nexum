#pragma once

// How the panels of the map tool name an object of the view of the world (CA-14 of slice 8; the plan, "A
// ferramenta do mapa" and "Dados de fora (INV-12)"), only in the development build and with nothing of
// ImGui. The texts are in Portuguese, the language of the panels.

#include "Mu/Characters/CharactersData.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/LogLine.hpp"

namespace mu::maptool {

// Adds the name of a player to `line`, or "sem nome" for an empty one. The name comes from the server
// (INV-12): each byte that is not UTF-8, and each control character, such as the end of a line, shows as "?".
// The panels show the line only as a text, never as a format nor as an identifier of ImGui. It asks for no
// memory (INV-13).
void AppendPlayerName(nexum::debug::LogLine& line, const world::ObjectName& name) noexcept;

// Adds the name of an object to `line`: the one of a player, as AppendPlayerName does; the one that
// `characters`, the data of the characters and of the monsters, gives to the number of the type of an NPC or
// of a monster; or that number, "tipo 14", for one that the data do not have, or without the data. It asks
// for no memory (INV-13).
void AppendObjectName(nexum::debug::LogLine& line, const world::WorldObject& object,
                      const nexum::core::Result<characters::CharactersData>& characters) noexcept;

} // namespace mu::maptool
