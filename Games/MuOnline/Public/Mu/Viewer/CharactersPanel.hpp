#pragma once

// The panel Characters of the shell of the authoring tools (CA-08 of slice 6; the plan, "Os painéis"), only
// in the development build: the classes of the data of the characters, each with its forms, and a click on a
// form opens its character in the model viewer, in place of the figure before (ModelViewer::OpenCharacter),
// and chooses it, for the Inspector, as the panel Models chooses a model. The data come from the data file
// that the viewer read before the first frame (Mu/Viewer/CharactersFile.hpp), or the reason why there are
// none. The panel draws with ImGui through the single header of the shell (Nexum/Authoring/Gui.hpp, ADR
// 0049), and its command, which the clicks call, has nothing of ImGui. The texts of the panel are in
// Portuguese, as the menu of the shell; the names and the sources come from the data, and the reasons, in
// English, from the reader and the viewer.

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

// A form of the data of the characters: the place of its class, and its place among the forms of the class.
struct FormPlace {
    std::size_t characterClass = 0;
    std::size_t form = 0;

    friend bool operator==(const FormPlace&, const FormPlace&) = default;
};

class CharactersPanel final : public nexum::authoring::Panel {
public:
    // The panel in the shell: its fixed name, which keeps it in the arrangement, its line in the Tools menu,
    // and the left side of the default arrangement, in a tab beside the panel Models.
    static constexpr nexum::authoring::PanelEntry kEntry{
        .name = "Characters", .title = "Personagens", .side = nexum::authoring::PanelSide::Left};

    // `data` is the data of the characters, or why there are none, and `cacheOpen` whether the viewer has a
    // cache, where the models of the figures come from. `modelKind` is the kind of a model in the shell whose
    // choice is `choice`, whose inspector shows the figure of the viewer (ModelInspector); the value of a
    // character chosen is the place of the line of its form among the lines of the forms, counted over the
    // classes, which that inspector does not need. `data`, `viewer` and `choice` must outlive the panel.
    CharactersPanel(const nexum::core::Result<characters::CharactersData>& data, bool cacheOpen,
                    ModelViewer& viewer, nexum::authoring::Selection& choice,
                    nexum::authoring::SelectionKind modelKind);

    // Draws, from the top: the character that could not be opened, and why (ModelViewer::Failure, of a
    // character); then, without a cache, that none is open; without data, why; and with them, how many
    // classes and forms the data have, the source of the class of the character marked, and each class, by
    // the name of its first form and with how many forms it has, with the line of each of its forms under it,
    // marked for the character marked (Marked). A click on a line does what Choose does. A frame asks for no
    // memory (INV-13).
    void Draw() override;

    // Opens the character of the form at `place` in the viewer, in place of the figure before, and chooses
    // it. The character that the viewer shows or loads is chosen without being opened again, and one that
    // could not be opened is opened again. A form that the data do not have, and a panel without a cache or
    // without data, change nothing.
    void Choose(FormPlace place);

    // The form of the character marked: the one that the panel opened last, while the viewer has it as the
    // figure it opened last, shown, loading, waiting or that could not be opened; nothing otherwise.
    [[nodiscard]] std::optional<FormPlace> Marked() const noexcept;
    // The middle of the line of the form at `place` in the last frame that drew the panel, in pixels of the
    // target of the shell, where a click reaches it; nothing for a form that it did not draw. The tests click
    // the lines there.
    [[nodiscard]] std::optional<nexum::core::Vec2> LineMiddle(FormPlace place) const noexcept;

private:
    // The place of the line of the form at `place` among the lines of the forms, counted over the classes;
    // nothing for a form that the data do not have.
    [[nodiscard]] std::optional<std::size_t> LineOf(FormPlace place) const noexcept;
    void DrawFailure() const;
    void DrawForms(const characters::CharactersData& data, const std::optional<FormPlace>& marked);

    const nexum::core::Result<characters::CharactersData>* m_data;
    bool m_cacheOpen;
    ModelViewer* m_viewer;
    nexum::authoring::Selection* m_choice;
    nexum::authoring::SelectionKind m_modelKind;
    // The place of the line of the first form of each class.
    std::vector<std::size_t> m_firstLines;
    // The middle of the line of each form in the last frame.
    std::vector<std::optional<nexum::core::Vec2>> m_middles;
    // The form that the panel opened last.
    std::optional<FormPlace> m_chosen;
};

} // namespace mu::viewer
