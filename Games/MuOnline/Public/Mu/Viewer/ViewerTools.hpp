#pragma once

// The tools of the model viewer (the plan of slice 5, "O MuClient com a casca"), only in the development
// build: the shell of the authoring tools (Engine/Authoring) over the screen of the viewer, with the panels
// Models, Animations and Controls and the inspectors of a model and of a clip, since slice 6 the panels
// Characters and Monsters (CA-08 of slice 6), which choose the figure they open as the panel Models chooses a
// model, for the inspector of a model, which shows the figure of the viewer, and the way of the input: each
// event goes to the shell first,
// and to the viewer only when the shell lets it through (CA-10 of slice 5).
// MuClient draws what the tools draw over the scene of the viewer, in its window, and gives them its events;
// the tests run the same tools without a window.

#include <cstdint>
#include <limits>
#include <memory>
#include <optional>

#include "Mu/Characters/CharactersData.hpp"
#include "Mu/Viewer/AnimationsPanel.hpp"
#include "Mu/Viewer/CharactersPanel.hpp"
#include "Mu/Viewer/ControlsPanel.hpp"
#include "Mu/Viewer/ModelInspector.hpp"
#include "Mu/Viewer/ModelList.hpp"
#include "Mu/Viewer/ModelViewer.hpp"
#include "Mu/Viewer/ModelsPanel.hpp"
#include "Mu/Viewer/MonstersPanel.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Authoring/Selection.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Jobs/JobSystem.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Platform/Window.hpp"
#include "Nexum/Render/OverlayList.hpp"
#include "Nexum/Render/TextureStore.hpp"
#include "Nexum/Time/Seconds.hpp"

namespace mu::viewer {

class ViewerTools {
public:
    // The places of the store of textures that the tools need for ImGui, beside those of the models: the
    // atlas of its letters and, in a frame in which the atlas grows more than once, each larger texture ImGui
    // makes, which keeps its place until ImGui destroys the old ones at the next frame (the notes of T13 of
    // slice 5, where one frame made 4).
    static constexpr std::uint32_t kGuiTextureRoom = 32;

    // Makes the shell, with the kind of a model and its inspector, which brings the Inspector panel, the kind
    // of a clip and its inspector, and the panels Models, Characters and Monsters, with `characters`, and
    // Animations and Controls, in that order in the Tools menu; and the list of the models of `cache`, which
    // a worker of `jobs` reads, or, without a cache (null), as in the capture of the proof scene with the
    // tools, a list that says no cache is open (CA-15 of slice 5), as the panels Characters and Monsters say
    // too. `characters` is the data of the characters and of the monsters that the viewer read, or why there
    // are none (Mu/Viewer/CharactersFile.hpp); without it (null), as in the capture of the proof scene with
    // the tools of slice 5, the tools have no panels Characters and Monsters. The shell writes its mark in
    // `log` (CA-03 of slice 5). The panels open in the default arrangement: Models, Characters, Monsters and
    // Animations in tabs on the left, the Inspector on the right and Controls at the bottom. `viewer`,
    // `jobs`, the cache, `characters`, `textures`, the store where the loader of the viewer sends the
    // textures and where ImGui sends its own, and `log` must outlive the tools, and the job system must stop
    // before the cache goes (ModelList).
    ViewerTools(ModelViewer& viewer, nexum::jobs::JobSystem& jobs, const nexum::assets::Vfs* cache,
                const nexum::core::Result<characters::CharactersData>* characters,
                nexum::render::TextureStore& textures, nexum::debug::Logger& log);

    ViewerTools(const ViewerTools&) = delete;
    ViewerTools& operator=(const ViewerTools&) = delete;
    ViewerTools(ViewerTools&&) = delete;
    ViewerTools& operator=(ViewerTools&&) = delete;
    // Releases from the store every texture that ImGui sent there, then destroys the shell, its panels and
    // the list.
    ~ViewerTools();

    // Gives an event of the window of the viewer to the shell, and then to the viewer only when the shell
    // lets it through (nexum::authoring::ToolShell::OnEvent): a drag or a turn of the wheel over a panel does
    // not move the camera, and a key typed in a field of text runs no shortcut of the viewer, while a button
    // or a key that goes up always reaches the viewer too. Returns what the viewer answers, or Continue for
    // an event that only the shell uses.
    [[nodiscard]] ViewerAnswer OnEvent(const nexum::platform::Event& event) noexcept;

    // A frame of the tools, at the first step of the frame of the viewer, before its loads and its ticks
    // (the plan of slice 5, "A ordem do quadro"): ImGui takes the events given since the frame before, the
    // panels draw, and may run the commands of the viewer, and the overlay of the tools is filled for the
    // drawing (Overlay). The viewer then frames its model in the center that no panel covers
    // (ModelViewer::SetSceneArea, the decision of the owner in slice 5, T24). `target` is the size in pixels
    // of what the frame is drawn into, and `sincePrevious` the time since the frame before. Returns an error
    // with the reason when the shell cannot fill the overlay (nexum::authoring::ToolShell::EndFrame), which
    // is then empty, so the frame draws only the scene, and the viewer frames its model in the whole target.
    [[nodiscard]] nexum::core::Result<void> Frame(nexum::platform::PixelSize target,
                                                  nexum::time::Seconds sincePrevious);

    // What the last frame of the tools draws over the scene of the viewer, with the textures of the store
    // (nexum::render::WindowTarget::PresentScene).
    [[nodiscard]] const nexum::render::OverlayList& Overlay() const noexcept { return m_overlay; }

    // Makes `window` take text when a field of text of the shell becomes active, and stop when none is
    // (nexum::authoring::ToolShell::WantsText), after a frame of the tools. The window opens without taking
    // text, and a field of text is active only after a frame, so the first call finds the window as it
    // opened. A change that the window refuses is returned once, with the reason, and asked again only when
    // the field changes again.
    [[nodiscard]] nexum::core::Result<void> FollowTextInput(nexum::platform::Window& window);

    // Chooses the model of the viewer for the Inspector, as a click on its line of the panel Models does, but
    // for a model that is in no list, such as the puppet of the proof scene (CA-15 of slice 5): the inspector
    // of a model shows the model of the viewer, whatever the value of the choice (ModelInspector), and the
    // value is kNotListed.
    void ChooseModelOfViewer() noexcept;
    // The value of the choice of a model that is in no list: no place of a list.
    static constexpr std::uint64_t kNotListed = std::numeric_limits<std::uint64_t>::max();

    // The shell, for its arrangement: read (ReadLayout) before the first frame, and written (WriteLayout)
    // after the last.
    [[nodiscard]] nexum::authoring::ToolShell& Shell() noexcept { return m_shell; }
    // The list of the models and the panels, for the tests.
    [[nodiscard]] const ModelList& List() const noexcept { return m_list; }
    [[nodiscard]] ModelsPanel& Models() const noexcept { return *m_models; }
    // The panels Characters and Monsters; null for tools made without the data of the characters.
    [[nodiscard]] CharactersPanel* Characters() const noexcept { return m_characters; }
    [[nodiscard]] MonstersPanel* Monsters() const noexcept { return m_monsters; }
    [[nodiscard]] AnimationsPanel& Animations() const noexcept { return *m_animations; }
    [[nodiscard]] ControlsPanel& Controls() const noexcept { return *m_controls; }
    // The inspector of a model, for the tests, which put the pointer on the line of a texture
    // (ModelInspector::TextureMiddle).
    [[nodiscard]] const ModelInspector& InspectorOfModel() const noexcept { return *m_modelInspector; }

private:
    ModelViewer* m_viewer;
    nexum::render::TextureStore* m_textures;
    // The panels point to the list, so it goes after the shell.
    ModelList m_list;
    nexum::authoring::ToolShell m_shell;
    // The kind of a model in the shell, added in the constructor.
    std::optional<nexum::authoring::SelectionKind> m_modelKind;
    // The inspector of a model and the panels, which the shell owns.
    ModelInspector* m_modelInspector = nullptr;
    ModelsPanel* m_models = nullptr;
    CharactersPanel* m_characters = nullptr;
    MonstersPanel* m_monsters = nullptr;
    AnimationsPanel* m_animations = nullptr;
    ControlsPanel* m_controls = nullptr;
    nexum::render::OverlayList m_overlay;
    // Whether the last change asked of the window was to take text.
    bool m_textAsked = false;
};

} // namespace mu::viewer
