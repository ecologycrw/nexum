#pragma once

// The panel Monsters of the shell of the authoring tools (CA-08 of slice 6; the plan, "Os painéis"), only in
// the development build: the monsters of the data of the characters, each with its number, its map and its
// level on the server, and a click on one opens it in the model viewer, in place of the figure before
// (ModelViewer::OpenMonster), and chooses it, for the Inspector, as the panel Models chooses a model. The
// data come from the data file that the viewer read before the first frame
// (Mu/Viewer/CharactersFile.hpp), or the reason why there are none. The panel draws with ImGui through the
// single header of the shell (Nexum/Authoring/Gui.hpp, ADR 0049), and its command, which the clicks call, has
// nothing of ImGui. The texts of the panel are in Portuguese, as the menu of the shell; the names, the maps
// and the sources come from the data, and the reasons, in English, from the reader and the viewer.

#include <cstddef>
#include <optional>
#include <vector>

#include "Mu/Characters/CharactersData.hpp"
#include "Mu/Viewer/ModelViewer.hpp"
#include "Nexum/Authoring/Panel.hpp"
#include "Nexum/Authoring/Selection.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"

namespace mu::viewer {

class MonstersPanel final : public nexum::authoring::Panel {
public:
    // The panel in the shell: its fixed name, which keeps it in the arrangement, its line in the Tools menu,
    // and the left side of the default arrangement, in a tab beside the panel Models.
    static constexpr nexum::authoring::PanelEntry kEntry{
        .name = "Monsters", .title = "Monstros", .side = nexum::authoring::PanelSide::Left};

    // `data` is the data of the characters, or why there are none, and `cacheOpen` whether the viewer has a
    // cache, where the models of the figures come from. `modelKind` is the kind of a model in the shell whose
    // choice is `choice`, whose inspector shows the figure of the viewer (ModelInspector); the value of a
    // monster chosen is its place in the data, which that inspector does not need. `data`, `viewer` and
    // `choice` must outlive the panel.
    MonstersPanel(const nexum::core::Result<characters::CharactersData>& data, bool cacheOpen,
                  ModelViewer& viewer, nexum::authoring::Selection& choice,
                  nexum::authoring::SelectionKind modelKind);

    // Draws, from the top: the monster that could not be opened, and why (ModelViewer::Failure, of a
    // monster); then, without a cache, that none is open; without data, why; and with them, how many monsters
    // the data have, the source of the monster marked, and the line of each monster, in the order of the
    // data, with its number, its name, its map and its level ("Nº 3, Spider: Lorencia, nível 2"), marked for
    // the monster marked (Marked). Only the lines in sight are drawn. A click on a line does what Choose
    // does. A frame asks for no memory (INV-13).
    void Draw() override;

    // Opens the monster at `monster` of the data in the viewer, in place of the figure before, and chooses
    // it. The monster that the viewer shows or loads is chosen without being opened again, and one that could
    // not be opened is opened again. A monster that the data do not have, and a panel without a cache or
    // without data, change nothing.
    void Choose(std::size_t monster);

    // The place in the data of the monster marked: the one that the panel opened last, while the viewer has
    // it as the figure it opened last, shown, loading, waiting or that could not be opened; nothing
    // otherwise.
    [[nodiscard]] std::optional<std::size_t> Marked() const noexcept;
    // The middle of the line of the monster at `monster` in the last frame that drew the panel, in pixels of
    // the target of the shell, where a click reaches it; nothing for a monster whose line it did not draw.
    // The tests click the lines there.
    [[nodiscard]] std::optional<nexum::core::Vec2> LineMiddle(std::size_t monster) const noexcept;

private:
    void DrawFailure() const;
    void DrawLines(const characters::CharactersData& data, std::optional<std::size_t> marked);

    const nexum::core::Result<characters::CharactersData>* m_data;
    bool m_cacheOpen;
    ModelViewer* m_viewer;
    nexum::authoring::Selection* m_choice;
    nexum::authoring::SelectionKind m_modelKind;
    // The middle of the line of each monster in the last frame.
    std::vector<std::optional<nexum::core::Vec2>> m_middles;
    // The monster that the panel opened last.
    std::optional<std::size_t> m_chosen;
};

} // namespace mu::viewer
