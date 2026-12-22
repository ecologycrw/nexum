#include "ToolPanels.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>

#include <imgui.h>
#include <imgui_internal.h>

#include "Nexum/Core/Assert.hpp"

namespace nexum::authoring {

namespace {

// The menu of the shell, in the language of the people who use the tools (specs/0005-imgui/spec.md).
constexpr const char* kToolsMenu = "Ferramentas";

// The name of the background with docking, from which ImGui makes its identifier: the same in every version,
// so a kept arrangement finds it.
constexpr std::string_view kBackgroundName = "Nexum tools background";

constexpr std::size_t kSideCount = 4;

// The lines of the section of the panels. ImGui leaves out a line it does not know in its own sections, and
// the section of the panels does the same.
constexpr std::string_view kOpenLine = "Open=1";
constexpr std::string_view kClosedLine = "Open=0";

// How the default arrangement cuts the background, in this order: the left side takes 0.32 of the width,
// where the titles of three tabs fit from a width of 960 pixels on (CA-13 of slice 6), the right side
// 0.2 / 0.68 of what is left, which is a fifth of the width when the left side is cut and about 0.29 of it
// when it is not, and the bottom a third of the height of the center. A side without panels is not cut, and
// the left side is cut when it or the lower left side has panels.
struct SideCut {
    PanelSide side;
    ImGuiDir direction;
    float share;
};

constexpr float kLeftShare = 0.32F;
constexpr float kRightShareOfWidth = 0.2F;

constexpr std::array<SideCut, 3> kSideCuts{{
    {.side = PanelSide::Left, .direction = ImGuiDir_Left, .share = kLeftShare},
    {.side = PanelSide::Right,
     .direction = ImGuiDir_Right,
     .share = kRightShareOfWidth / (1.0F - kLeftShare)},
    {.side = PanelSide::Bottom, .direction = ImGuiDir_Down, .share = 1.0F / 3.0F},
}};

// The lower left side takes the lower two fifths of the left side, when the left side has panels too.
constexpr float kLowerLeftShare = 0.4F;

[[nodiscard]] constexpr std::size_t SideIndex(PanelSide side) noexcept {
    return static_cast<std::size_t>(side);
}

[[nodiscard]] constexpr bool IsAsciiLetterOrDigit(char letter) noexcept {
    return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z') ||
           (letter >= '0' && letter <= '9');
}

// The rule of PanelEntry::name: ASCII letters, digits and spaces, not empty and without a space at either
// end.
[[nodiscard]] constexpr bool IsPanelName(std::string_view name) noexcept {
    if (name.empty() || name.front() == ' ' || name.back() == ' ') {
        return false;
    }
    return std::ranges::all_of(name,
                               [](char letter) { return letter == ' ' || IsAsciiLetterOrDigit(letter); });
}

[[nodiscard]] std::string Quoted(std::string_view text) {
    return "\"" + std::string(text) + "\"";
}

[[nodiscard]] core::Result<void> CheckEntry(const PanelEntry& entry) {
    if (entry.name.empty()) {
        return core::MakeError("the name of a panel is empty");
    }
    if (!IsPanelName(entry.name)) {
        return core::MakeError("the name of the panel " + Quoted(entry.name) +
                               " must be ASCII letters, digits and spaces, without a space at either end");
    }
    if (entry.title.empty()) {
        return core::MakeError("the panel " + Quoted(entry.name) + " has no text for the Tools menu");
    }
    if (entry.title.find("##") != std::string_view::npos) {
        return core::MakeError("the text of the panel " + Quoted(entry.name) +
                               " has \"##\", which ImGui does not show");
    }
    return {};
}

} // namespace

core::Result<void> ToolPanels::Add(const PanelEntry& entry, std::unique_ptr<Panel> panel) {
    NEXUM_ASSERT(panel != nullptr);
    NEXUM_ASSERT(SideIndex(entry.side) < kSideCount);
    if (core::Result<void> checked = CheckEntry(entry); !checked) {
        return checked;
    }
    if (Find(entry.name) != nullptr) {
        return core::MakeError("the shell already has a panel named " + Quoted(entry.name));
    }
    if (m_count == kCapacity) {
        return core::MakeError("the shell holds at most " + std::to_string(kCapacity) + " panels, so " +
                               Quoted(entry.name) + " does not fit");
    }
    Slot& slot = m_slots.at(m_count);
    slot.name = entry.name;
    slot.menuLine = std::string(entry.title) + "##" + slot.name;
    slot.windowTitle = std::string(entry.title) + "###" + slot.name;
    slot.side = entry.side;
    slot.open = true;
    slot.panel = std::move(panel);
    ++m_count;
    return {};
}

ImGuiID ToolPanels::BackgroundId() noexcept {
    return ImHashStr(kBackgroundName.data(), kBackgroundName.size());
}

bool ToolPanels::IsOpen(std::string_view name) const noexcept {
    const Slot* const slot = Find(name);
    return slot != nullptr && slot->open;
}

void ToolPanels::Draw() {
    // The menu first: it takes the top of the target, and the background is what is left under it.
    DrawMenu();
    const ImGuiID background = BackgroundId();
    if (ImGui::DockBuilderGetNode(background) == nullptr) {
        BuildDefaultArrangement(background);
    }
    // The center is never a place to dock, so it always shows the scene, and with nothing in it, the pointer
    // over it goes to the program.
    ImGui::DockSpaceOverViewport(background, ImGui::GetMainViewport(),
                                 ImGuiDockNodeFlags_PassthruCentralNode |
                                     ImGuiDockNodeFlags_NoDockingOverCentralNode);
    KeepSceneArea(background);
    DrawWindows();
}

void ToolPanels::AddSettingsSection() {
    NEXUM_ASSERT(ImGui::FindSettingsHandler(kSettingsSection) == nullptr);
    ImGuiSettingsHandler handler;
    handler.TypeName = kSettingsSection;
    handler.TypeHash = ImHashStr(kSettingsSection);
    handler.ReadOpenFn = &ToolPanels::OpenSettingsEntry;
    handler.ReadLineFn = &ToolPanels::ReadSettingsLine;
    handler.WriteAllFn = &ToolPanels::WriteSettings;
    handler.UserData = this;
    ImGui::AddSettingsHandler(&handler);
}

// The entry of a panel is its slot; a name the shell does not have has no entry, so its lines are left out.
void* ToolPanels::OpenSettingsEntry(ImGuiContext* /*context*/, ImGuiSettingsHandler* handler,
                                    const char* name) {
    auto* const panels = static_cast<ToolPanels*>(handler->UserData);
    return panels->Find(std::string_view{name});
}

void ToolPanels::ReadSettingsLine(ImGuiContext* /*context*/, ImGuiSettingsHandler* /*handler*/, void* entry,
                                  const char* line) {
    auto* const slot = static_cast<Slot*>(entry);
    const std::string_view text{line};
    if (text == kOpenLine) {
        slot->open = true;
    } else if (text == kClosedLine) {
        slot->open = false;
    }
}

void ToolPanels::WriteSettings(ImGuiContext* /*context*/, ImGuiSettingsHandler* handler,
                               ImGuiTextBuffer* out) {
    const auto append = [out](std::string_view text) { out->append(text.data(), text.data() + text.size()); };
    const auto* const panels = static_cast<const ToolPanels*>(handler->UserData);
    for (const Slot& slot : panels->Filled()) {
        append("[");
        append(kSettingsSection);
        append("][");
        append(slot.name);
        append("]\n");
        append(slot.open ? kOpenLine : kClosedLine);
        append("\n\n");
    }
}

const ToolPanels::Slot* ToolPanels::Find(std::string_view name) const noexcept {
    const std::span<const Slot> filled = Filled();
    const auto found = std::ranges::find_if(filled, [name](const Slot& slot) { return slot.name == name; });
    return found == filled.end() ? nullptr : &*found;
}

ToolPanels::Slot* ToolPanels::Find(std::string_view name) noexcept {
    const std::span<Slot> filled = Filled();
    const auto found = std::ranges::find_if(filled, [name](const Slot& slot) { return slot.name == name; });
    return found == filled.end() ? nullptr : &*found;
}

bool ToolPanels::HasPanelOn(PanelSide side) const noexcept {
    return std::ranges::any_of(Filled(), [side](const Slot& slot) { return slot.side == side; });
}

void ToolPanels::DrawMenu() {
    if (!ImGui::BeginMainMenuBar()) {
        return;
    }
    if (ImGui::BeginMenu(kToolsMenu)) {
        for (Slot& slot : Filled()) {
            ImGui::MenuItem(slot.menuLine.c_str(), nullptr, &slot.open);
        }
        // Without the navigation of ImGui by the keyboard, Esc would not close the menu; the shell keeps the
        // key while the menu is open (ToolShell::OnEvent), so it does not reach the program either.
        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndMenu();
    }
    ImGui::EndMainMenuBar();
}

// Built by the docking functions of ImGui (imgui_internal.h), before the background is drawn for the first
// time. Each panel is docked by the identifier of its window, open or not, so a closed panel opens on its
// side.
void ToolPanels::BuildDefaultArrangement(ImGuiID background) const {
    const ImGuiViewport* const viewport = ImGui::GetMainViewport();
    ImGui::DockBuilderAddNode(background, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodePos(background, viewport->WorkPos);
    ImGui::DockBuilderSetNodeSize(background, viewport->WorkSize);
    std::array<ImGuiID, kSideCount> sides{};
    ImGuiID center = background;
    const bool hasLower = HasPanelOn(PanelSide::LowerLeft);
    for (const SideCut& cut : kSideCuts) {
        if (HasPanelOn(cut.side) || (cut.side == PanelSide::Left && hasLower)) {
            sides.at(SideIndex(cut.side)) =
                ImGui::DockBuilderSplitNode(center, cut.direction, cut.share, nullptr, &center);
        }
    }
    // The lower left side is cut from the bottom of the left side, or is the whole left side when it has the
    // only panels there.
    ImGuiID& left = sides.at(SideIndex(PanelSide::Left));
    if (hasLower) {
        sides.at(SideIndex(PanelSide::LowerLeft)) =
            HasPanelOn(PanelSide::Left)
                ? ImGui::DockBuilderSplitNode(left, ImGuiDir_Down, kLowerLeftShare, nullptr, &left)
                : left;
    }
    for (const Slot& slot : Filled()) {
        ImGui::DockBuilderDockWindow(slot.windowTitle.c_str(), sides.at(SideIndex(slot.side)));
    }
    ImGui::DockBuilderFinish(background);
}

// ImGui lays the background out when it is drawn (DockSpaceOverViewport), so its center is the one of this
// frame: as large as the background under the menu without panels, and larger when a panel closes. The places
// of the dock come in whole pixels.
void ToolPanels::KeepSceneArea(ImGuiID background) {
    const ImGuiDockNode* const center = ImGui::DockBuilderGetCentralNode(background);
    if (center == nullptr) {
        m_sceneArea.reset();
        return;
    }
    const auto pixels = [](float value) { return static_cast<std::int32_t>(std::lround(value)); };
    m_sceneArea = render::ClipRect{.x = pixels(center->Pos.x),
                                   .y = pixels(center->Pos.y),
                                   .width = pixels(center->Size.x),
                                   .height = pixels(center->Size.y)};
}

void ToolPanels::DrawWindows() {
    for (Slot& slot : Filled()) {
        if (!slot.open) {
            continue;
        }
        // Begin says whether the window is seen: a panel in a tab that is not chosen is not drawn.
        if (ImGui::Begin(slot.windowTitle.c_str(), &slot.open)) {
            slot.panel->Draw();
        }
        ImGui::End();
    }
}

} // namespace nexum::authoring
