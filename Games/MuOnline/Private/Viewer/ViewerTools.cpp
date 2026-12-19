#include "Mu/Viewer/ViewerTools.hpp"

#include <memory>
#include <optional>
#include <string_view>
#include <utility>

#include "Mu/Viewer/AnimationInspector.hpp"
#include "Mu/Viewer/ModelInspector.hpp"
#include "Nexum/Authoring/Inspector.hpp"
#include "Nexum/Authoring/Panel.hpp"
#include "Nexum/Authoring/Selection.hpp"
#include "Nexum/Core/Assert.hpp"

namespace mu::viewer {

namespace authoring = nexum::authoring;
namespace core = nexum::core;
namespace render = nexum::render;

namespace {

// The kinds and the panels of the tools are fixed, added once before the first frame, so the shell refuses
// one only when the code is wrong.
[[nodiscard]] authoring::SelectionKind AddKind(authoring::ToolShell& shell, std::string_view title,
                                               std::unique_ptr<authoring::Inspector> inspector) {
    core::Result<authoring::SelectionKind> kind = shell.AddSelectionKind(title, std::move(inspector));
    NEXUM_ASSERT(kind.has_value());
    return *kind;
}

template <typename Made>
[[nodiscard]] Made* AddPanel(authoring::ToolShell& shell, const authoring::PanelEntry& entry,
                             std::unique_ptr<Made> panel) {
    Made* const added = panel.get();
    const core::Result<void> taken = shell.AddPanel(entry, std::move(panel));
    NEXUM_ASSERT(taken.has_value());
    return added;
}

} // namespace

ViewerTools::ViewerTools(ModelViewer& viewer, nexum::jobs::JobSystem& jobs, const nexum::assets::Vfs* cache,
                         const nexum::core::Result<characters::CharactersData>* characters,
                         nexum::render::TextureStore& textures, nexum::debug::Logger& log)
    : m_viewer(&viewer), m_textures(&textures), m_list(jobs, cache, log), m_shell(log) {
    // The first kind brings the Inspector, which the panels need for their choices.
    auto modelInspector = std::make_unique<ModelInspector>(viewer, textures);
    m_modelInspector = modelInspector.get();
    const authoring::SelectionKind modelKind = AddKind(m_shell, kModelKindTitle, std::move(modelInspector));
    m_modelKind = modelKind;
    const authoring::SelectionKind animationKind =
        AddKind(m_shell, kAnimationKindTitle, std::make_unique<AnimationInspector>(viewer));
    m_models = AddPanel(m_shell, ModelsPanel::kEntry,
                        std::make_unique<ModelsPanel>(m_list, viewer, m_shell.Choice(), modelKind));
    if (characters != nullptr) {
        const bool cacheOpen = cache != nullptr;
        // A figure that they open is chosen as a model is: the inspector of a model shows the figure of the
        // viewer.
        m_characters = AddPanel(
            m_shell, CharactersPanel::kEntry,
            std::make_unique<CharactersPanel>(*characters, cacheOpen, viewer, m_shell.Choice(), modelKind));
        m_monsters = AddPanel(
            m_shell, MonstersPanel::kEntry,
            std::make_unique<MonstersPanel>(*characters, cacheOpen, viewer, m_shell.Choice(), modelKind));
    }
    m_animations = AddPanel(m_shell, AnimationsPanel::kEntry,
                            std::make_unique<AnimationsPanel>(viewer, m_shell.Choice(), animationKind));
    m_controls = AddPanel(m_shell, ControlsPanel::kEntry, std::make_unique<ControlsPanel>(viewer));
}

ViewerTools::~ViewerTools() {
    m_shell.ReleaseTextures(*m_textures);
}

ViewerAnswer ViewerTools::OnEvent(const nexum::platform::Event& event) noexcept {
    if (m_shell.OnEvent(event) == authoring::EventUse::Shell) {
        return ViewerAnswer::Continue;
    }
    return m_viewer->OnEvent(event);
}

core::Result<void> ViewerTools::Frame(nexum::platform::PixelSize target, nexum::time::Seconds sincePrevious) {
    m_shell.BeginFrame(target, sincePrevious);
    m_shell.DrawTools();
    core::Result<void> drawn = m_shell.EndFrame(*m_textures, m_overlay);
    // The viewer frames the model in the center that no panel covers, or in the whole target when the frame
    // draws no tools (the decision of the owner in slice 5, T24).
    m_viewer->SetSceneArea(drawn ? m_shell.SceneArea() : std::nullopt);
    return drawn;
}

core::Result<void> ViewerTools::FollowTextInput(nexum::platform::Window& window) {
    const bool wanted = m_shell.WantsText();
    if (wanted == m_textAsked) {
        return {};
    }
    m_textAsked = wanted;
    return wanted ? window.StartTextInput() : window.StopTextInput();
}

void ViewerTools::ChooseModelOfViewer() noexcept {
    m_shell.Choice().Choose(*m_modelKind, kNotListed);
}

} // namespace mu::viewer
