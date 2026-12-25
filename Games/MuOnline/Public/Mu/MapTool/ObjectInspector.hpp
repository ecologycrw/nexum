#pragma once

// The inspector of an object in the shell of the map tool (CA-14 of slice 8; the plan, "A ferramenta do
// mapa"), only in the development build: what the Inspector shows when an object of the view of the world is
// chosen (MapChoice.hpp): the character of the session, another player, or an NPC or a monster. It shows only
// what the view knows, which is what the server said, and never changes it (INV-01 and INV-04). It draws with
// ImGui through the single header of the shell (Nexum/Authoring/Gui.hpp, ADR 0049), and its texts are in
// Portuguese, as the menu of the shell.

#include <cstdint>

#include "Mu/Characters/CharactersData.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/Authoring/Inspector.hpp"
#include "Nexum/Core/Result.hpp"

namespace mu::maptool {

class ObjectInspector final : public nexum::authoring::Inspector {
public:
    // `world` is the view of the session, or an empty one without a session. `characters` is the data of the
    // characters and of the monsters, which has the names of the monsters, or why there are none. Both must
    // outlive the inspector.
    ObjectInspector(const world::WorldView& world,
                    const nexum::core::Result<characters::CharactersData>& characters);

    // Draws the object with this value of the choice (ValueOfObject): what it is and its name
    // (ObjectNames.hpp), its id, the cell where it stands, or the two of its walk, and its direction, as the
    // number of the server; of an NPC or a monster, also the number of its type, and why there are no names,
    // without the data; of a player, the class, as the number of the server, the pose, the marks, how many
    // effects it shows and each item it wears; and of the character of the session, also its map and its
    // values. An object that is not in view says only that. A frame asks for no memory (INV-13).
    void Draw(std::uint64_t value) override;

private:
    const world::WorldView* m_world;
    const nexum::core::Result<characters::CharactersData>* m_characters;
};

} // namespace mu::maptool
