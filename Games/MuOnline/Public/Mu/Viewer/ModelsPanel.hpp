#pragma once

// The panel Models of the shell of the authoring tools (CA-11 of slice 5; the plan, "A lista dos modelos"),
// only in the development build: the models of the list of the cache, with a search, and a click on one opens
// it in the model viewer, in place of the one before, and chooses it, for the Inspector. The panel draws with
// ImGui through the single header of the shell (Nexum/Authoring/Gui.hpp, ADR 0049), and its commands, which
// the search and the clicks call, have nothing of ImGui. The texts of the panel are in Portuguese, as the
// menu of the shell; the reasons, which name the files, come in English from the engine.

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "Mu/Viewer/ModelList.hpp"
#include "Mu/Viewer/ModelViewer.hpp"
#include "Nexum/Authoring/Panel.hpp"
#include "Nexum/Authoring/Selection.hpp"
#include "Nexum/Core/Math.hpp"

namespace mu::viewer {

// The title of the kind of thing that the panel chooses, a model, as the Inspector shows it
// (nexum::authoring::ToolShell::AddSelectionKind).
inline constexpr std::string_view kModelKindTitle = "Modelo";

class ModelsPanel final : public nexum::authoring::Panel {
public:
    // The panel in the shell: its fixed name, which keeps it in the arrangement, its line in the Tools menu,
    // and the left side of the default arrangement.
    static constexpr nexum::authoring::PanelEntry kEntry{
        .name = "Models", .title = "Modelos", .side = nexum::authoring::PanelSide::Left};
    // The room of the search, in bytes, with the zero at its end.
    static constexpr std::size_t kSearchRoom = 128;

    // `list`, `viewer` and `choice` must outlive the panel. `modelKind` is the kind of a model in the shell
    // whose choice is `choice`, and the value of a model chosen is its place in the list.
    ModelsPanel(const ModelList& list, ModelViewer& viewer, nexum::authoring::Selection& choice,
                nexum::authoring::SelectionKind modelKind);

    // Draws, from the top: the loose model that could not be opened, and why (ModelViewer::Failure); then,
    // while the list is read, that it is read; without a list, why, or that no cache is open (CA-15 of slice
    // 5); and with it, the search, how many models it shows, and the line of each model it shows, marked for
    // the loose model that the viewer opened last (ModelViewer::ModelName). A character or a monster, which
    // have their panels, is neither marked nor said here. Only the lines in sight are drawn. Typing in the
    // search does what Search does, and a click on a line does what Choose does. After the first frame with
    // the list, which makes room for its lines, a frame asks for no memory (INV-13).
    void Draw() override;

    // The commands of the panel, which the search and the clicks call.

    // Shows only the models whose names have `part`, without telling an ASCII capital letter from its small
    // one; an empty part shows them all. A part longer than kSearchRoom − 1 bytes is cut there, between two
    // characters of UTF-8.
    void Search(std::string_view part);
    // Opens the model at `place` of the list in the viewer, in place of the figure before, and chooses it.
    // The model that the viewer shows or loads is chosen without being opened again, and one that could not
    // be opened is opened again; a character or a monster with the name of the model is not that model. A
    // place that the list does not have changes nothing.
    void Choose(std::size_t place);

    // The places in the list of the models that the search shows, in their order; none before the list is
    // there.
    [[nodiscard]] std::span<const std::size_t> Shown() const noexcept { return m_shown; }
    // The text of the search.
    [[nodiscard]] std::string_view SearchText() const noexcept;
    // The place in the list of the loose model that the viewer opened last, whose line is marked; nothing
    // when the list does not have it, or when the viewer opened a character or a monster last. The names are
    // compared without telling an ASCII capital letter from its small one, as the VFS finds them.
    [[nodiscard]] std::optional<std::size_t> Marked() const noexcept;
    // How many lines of models the last Draw drew: those in sight, and every line in a frame in which ImGui
    // writes what it shows to a log (ImGui::LogToClipboard).
    [[nodiscard]] std::size_t LinesDrawn() const noexcept { return m_linesDrawn; }
    // The middle of the field of the search in the last frame that drew it, in pixels of the target of the
    // shell, where a click gives it the keyboard; nothing before a frame drew it, which needs the list. The
    // tests click it there.
    [[nodiscard]] std::optional<nexum::core::Vec2> SearchMiddle() const noexcept { return m_searchMiddle; }

private:
    // Once the list is there: makes room for its lines, and applies the search.
    void TakeList();
    // Whether the viewer opened the loose model `name` last, shown, loading, waiting or that failed.
    [[nodiscard]] bool IsOpened(std::string_view name) const noexcept;
    void ApplySearch() noexcept;
    void DrawFailure() const;
    void DrawList();
    void DrawLines();

    const ModelList* m_list;
    ModelViewer* m_viewer;
    nexum::authoring::Selection* m_choice;
    nexum::authoring::SelectionKind m_modelKind;
    std::array<char, kSearchRoom> m_search{};
    bool m_listTaken = false;
    std::vector<std::size_t> m_shown;
    std::size_t m_linesDrawn = 0;
    std::optional<nexum::core::Vec2> m_searchMiddle;
};

} // namespace mu::viewer
