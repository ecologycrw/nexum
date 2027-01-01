#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include <imgui.h>

#include "Nexum/Authoring/Panel.hpp"
#include "Nexum/Authoring/ToolArrangement.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Render/OverlayList.hpp"

// The handler of a section of the settings of ImGui (imgui_internal.h).
struct ImGuiSettingsHandler;

namespace nexum::authoring {

// The panels of the shell, the Tools menu with a line for each one and the background with docking where
// their windows go (CA-07 of slice 5). It holds a fixed number of panels: adding one asks for the memory of
// its texts once, and drawing them asks for none of its own (INV-13). It calls ImGui, so the shell makes its
// context the current one first.
class ToolPanels {
public:
    static constexpr std::size_t kCapacity = 32;
    // The section of the panels in the settings of ImGui (AddSettingsSection).
    static constexpr const char* kSettingsSection = "Nexum Panel";

    // The default arrangement cuts the background by `shares`, which CheckArrangement took.
    explicit ToolPanels(const SideShares& shares) noexcept : m_shares(shares) {}

    // The identifier of the background with docking, the same in every version, so a kept arrangement finds
    // it.
    [[nodiscard]] static ImGuiID BackgroundId() noexcept;

    // Adds a panel, open. Returns an error with the reason, and changes nothing, when the entry breaks the
    // rules of PanelEntry, when a panel of that name is already here and when the panels are full.
    [[nodiscard]] core::Result<void> Add(const PanelEntry& entry, std::unique_ptr<Panel> panel);

    // Whether a panel of that name is here and open.
    [[nodiscard]] bool IsOpen(std::string_view name) const noexcept;

    // Whether a panel of that name is here, and the last Draw drew its content.
    [[nodiscard]] bool IsSeen(std::string_view name) const noexcept;

    // Puts the panel of that name in front of the ones in the same place, from the next Draw on that finds it
    // docked (ToolShell::BringToFront).
    void BringToFront(std::string_view name) noexcept;

    // Adds the section of the panels to the settings of the current context of ImGui, once, before the
    // context reads or writes them: for each panel, "[Nexum Panel][name]" and then the line "Open=1" or
    // "Open=0". The context then reads the section with the rest of the arrangement and writes it with the
    // rest (CA-08 of slice 5). These panels must stay where they are while the context lives.
    void AddSettingsSection();

    // Draws the menu, the background and the open panels in a frame of ImGui. Without an arrangement of the
    // background, it builds the default one first.
    void Draw();

    // The center of the background in the last Draw, in pixels of the target, or an empty area at its corner
    // when a panel covered it; the part that the panel that shows the scene left to it, when that one was
    // drawn; nothing before the first Draw.
    [[nodiscard]] const std::optional<render::ClipRect>& SceneArea() const noexcept { return m_sceneArea; }

private:
    struct Slot {
        std::string name;
        // The text of the menu, then "##" and the name, so each line has an identifier of its own.
        std::string menuLine;
        // The text of the menu, then "###" and the name, so the window keeps the identifier of the name.
        std::string windowTitle;
        PanelSide side = PanelSide::Left;
        bool showsScene = false;
        bool open = true;
        // Whether its content was drawn in the last Draw.
        bool drawn = false;
        std::unique_ptr<Panel> panel;
    };

    [[nodiscard]] std::span<Slot> Filled() noexcept { return std::span(m_slots).first(m_count); }
    [[nodiscard]] std::span<const Slot> Filled() const noexcept { return std::span(m_slots).first(m_count); }
    [[nodiscard]] const Slot* Find(std::string_view name) const noexcept;
    [[nodiscard]] Slot* Find(std::string_view name) noexcept;

    // The functions of the section of the panels, which ImGui calls with these panels as the user data of the
    // handler.
    static void* OpenSettingsEntry(ImGuiContext* context, ImGuiSettingsHandler* handler, const char* name);
    static void ReadSettingsLine(ImGuiContext* context, ImGuiSettingsHandler* handler, void* entry,
                                 const char* line);
    static void WriteSettings(ImGuiContext* context, ImGuiSettingsHandler* handler, ImGuiTextBuffer* out);
    [[nodiscard]] bool HasPanelOn(PanelSide side) const noexcept;
    // The panel that shows the scene, or null without one.
    [[nodiscard]] const Slot* PanelOfScene() const noexcept;

    void DrawMenu();
    void BuildDefaultArrangement(ImGuiID background) const;
    // Chooses the tab that BringToFront asked for, once its window is docked.
    void ChooseTab();
    void DrawBackground(ImGuiID background) const;
    void DrawWindows(ImGuiID background);
    // Keeps the next window, the one of the panel that shows the scene, docked on the background.
    static void KeepDocked(const Slot& slot, ImGuiID background);
    void KeepSceneArea(ImGuiID background);
    // Paints the background, but for the area of the scene.
    void PaintAroundTheScene(ImGuiID background) const;

    SideShares m_shares;
    std::array<Slot, kCapacity> m_slots;
    std::size_t m_count = 0;
    std::optional<render::ClipRect> m_sceneArea;
    // The panel that BringToFront asked for, until its tab is chosen. The slots never move.
    const Slot* m_toFront = nullptr;
};

} // namespace nexum::authoring
