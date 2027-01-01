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

constexpr std::size_t kSideCount = 6;

// The lines of the section of the panels. ImGui leaves out a line it does not know in its own sections, and
// the section of the panels does the same.
constexpr std::string_view kOpenLine = "Open=1";
constexpr std::string_view kClosedLine = "Open=0";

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
    if (const Slot* const seenThrough = PanelOfScene(); entry.showsScene && seenThrough != nullptr) {
        return core::MakeError("the scene is already seen through the panel " + Quoted(seenThrough->name) +
                               ", so not through " + Quoted(entry.name) + " too");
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
    slot.showsScene = entry.showsScene;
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

bool ToolPanels::IsSeen(std::string_view name) const noexcept {
    const Slot* const slot = Find(name);
    return slot != nullptr && slot->drawn;
}

void ToolPanels::BringToFront(std::string_view name) noexcept {
    m_toFront = Find(name);
}

void ToolPanels::Draw() {
    // The menu first: it takes the top of the target, and the background is what is left under it.
    DrawMenu();
    const ImGuiID background = BackgroundId();
    if (ImGui::DockBuilderGetNode(background) == nullptr) {
        BuildDefaultArrangement(background);
    }
    ChooseTab();
    DrawBackground(background);
    DrawWindows(background);
    KeepSceneArea(background);
    if (PanelOfScene() != nullptr) {
        PaintAroundTheScene(background);
    }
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

const ToolPanels::Slot* ToolPanels::PanelOfScene() const noexcept {
    const std::span<const Slot> filled = Filled();
    const auto found = std::ranges::find_if(filled, &Slot::showsScene);
    return found == filled.end() ? nullptr : &*found;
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
// side. A side without panels is not cut, and the left and the right side are cut when they or their lower
// part have panels. The order of the cuts gives the nodes their identifiers, which a kept arrangement has.
void ToolPanels::BuildDefaultArrangement(ImGuiID background) const {
    const ImGuiViewport* const viewport = ImGui::GetMainViewport();
    ImGui::DockBuilderAddNode(background, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodePos(background, viewport->WorkPos);
    ImGui::DockBuilderSetNodeSize(background, viewport->WorkSize);
    std::array<ImGuiID, kSideCount> sides{};
    ImGuiID& center = sides.at(SideIndex(PanelSide::Center));
    center = background;
    const auto cutSide = [this, &sides, &center](PanelSide side, PanelSide lower, ImGuiDir direction,
                                                 float share) {
        if (HasPanelOn(side) || HasPanelOn(lower)) {
            sides.at(SideIndex(side)) =
                ImGui::DockBuilderSplitNode(center, direction, share, nullptr, &center);
        }
    };
    cutSide(PanelSide::Left, PanelSide::LowerLeft, ImGuiDir_Left, m_shares.left);
    // The share of the width that the left side leaves, whether it was cut or not (SideShares::right).
    cutSide(PanelSide::Right, PanelSide::LowerRight, ImGuiDir_Right, m_shares.right / (1.0F - m_shares.left));
    cutSide(PanelSide::Bottom, PanelSide::Bottom, ImGuiDir_Down, m_shares.bottom);
    // The lower part of a side is cut from its bottom, or is the whole side when it has the only panels
    // there.
    const auto cutLower = [this, &sides](PanelSide side, PanelSide lower, float share) {
        if (!HasPanelOn(lower)) {
            return;
        }
        ImGuiID& whole = sides.at(SideIndex(side));
        sides.at(SideIndex(lower)) =
            HasPanelOn(side) ? ImGui::DockBuilderSplitNode(whole, ImGuiDir_Down, share, nullptr, &whole)
                             : whole;
    };
    cutLower(PanelSide::Left, PanelSide::LowerLeft, m_shares.lowerLeft);
    cutLower(PanelSide::Right, PanelSide::LowerRight, m_shares.lowerRight);
    for (const Slot& slot : Filled()) {
        ImGui::DockBuilderDockWindow(slot.windowTitle.c_str(), sides.at(SideIndex(slot.side)));
    }
    ImGui::DockBuilderFinish(background);
}

// The tabs of a place of the dock are made when it is drawn for the first time, with the one that the place
// kept in front (SelectedTabId). While they live, the tab of the window with the focus is in front of the
// ones beside it, as after a click on it, so the window gets the focus too.
void ToolPanels::ChooseTab() {
    if (m_toFront == nullptr) {
        return;
    }
    if (!m_toFront->open) {
        m_toFront = nullptr;
        return;
    }
    ImGuiWindow* const window = ImGui::FindWindowByName(m_toFront->windowTitle.c_str());
    if (window == nullptr || window->DockNode == nullptr) {
        return;
    }
    window->DockNode->SelectedTabId = window->TabId;
    ImGui::FocusWindow(window);
    m_toFront = nullptr;
}

void ToolPanels::DrawBackground(ImGuiID background) const {
    // With nothing in it, the center shows the scene, and the pointer over it goes to the program. Without a
    // panel of the center, it is never a place to dock, so it always shows the scene. A tool with one lets
    // windows dock there, so a panel dragged out of the center goes back to it.
    ImGuiDockNodeFlags flags = ImGuiDockNodeFlags_PassthruCentralNode;
    if (!HasPanelOn(PanelSide::Center)) {
        flags |= ImGuiDockNodeFlags_NoDockingOverCentralNode;
    }
    // ImGui paints the background, with a hole only at an empty center. With a panel that shows the scene,
    // the shell paints it instead (PaintAroundTheScene), and ImGui, nothing.
    const bool leavesItToTheShell = PanelOfScene() != nullptr;
    if (leavesItToTheShell) {
        ImGui::PushStyleColor(ImGuiCol_WindowBg, IM_COL32_BLACK_TRANS);
    }
    ImGui::DockSpaceOverViewport(background, ImGui::GetMainViewport(), flags);
    if (leavesItToTheShell) {
        ImGui::PopStyleColor();
    }
}

// ImGui lays the background out when it is drawn (DockSpaceOverViewport), so its center is the one of this
// frame: as large as the background under the menu without panels, and larger when a panel closes. The places
// of the dock come in whole pixels. It comes after the windows, which dock when they are drawn: a window that
// this frame drew in the center covers it, and one that was closed is still in the node, but not drawn.
void ToolPanels::KeepSceneArea(ImGuiID background) {
    if (const Slot* const slot = PanelOfScene(); slot != nullptr && slot->drawn) {
        m_sceneArea = slot->panel->SceneArea();
        return;
    }
    const ImGuiDockNode* const center = ImGui::DockBuilderGetCentralNode(background);
    if (center == nullptr) {
        m_sceneArea.reset();
        return;
    }
    const auto pixels = [](float value) { return static_cast<std::int32_t>(std::lround(value)); };
    const bool covered =
        std::ranges::any_of(center->Windows, [](const ImGuiWindow* window) { return window->Active; });
    m_sceneArea = render::ClipRect{.x = pixels(center->Pos.x),
                                   .y = pixels(center->Pos.y),
                                   .width = covered ? 0 : pixels(center->Size.x),
                                   .height = covered ? 0 : pixels(center->Size.y)};
}

// Behind every window, in the color of theirs, so nothing of the scene shows between them nor in the rest of
// the window that leaves a part of itself to it.
void ToolPanels::PaintAroundTheScene(ImGuiID background) const {
    const ImGuiDockNode* const whole = ImGui::DockBuilderGetNode(background);
    if (whole == nullptr) {
        return;
    }
    ImDrawList* const list = ImGui::GetBackgroundDrawList(ImGui::GetMainViewport());
    const ImU32 color = ImGui::GetColorU32(ImGuiCol_WindowBg);
    const ImRect all = whole->Rect();
    const render::ClipRect scene = m_sceneArea.value_or(render::ClipRect{});
    if (scene.width <= 0 || scene.height <= 0) {
        list->AddRectFilled(all.Min, all.Max, color);
        return;
    }
    const ImVec2 corner{static_cast<float>(scene.x), static_cast<float>(scene.y)};
    const ImVec2 end{corner.x + static_cast<float>(scene.width), corner.y + static_cast<float>(scene.height)};
    ImGui::RenderRectFilledWithHole(list, all, ImRect(corner, end), color, 0.0F);
}

// The arrangement says where on the background the window is docked. One that does not have it leaves it in
// the center, and so does a place that floats, as when all the tabs of the center are dragged out together.
void ToolPanels::KeepDocked(const Slot& slot, ImGuiID background) {
    const ImGuiDockNode* const center = ImGui::DockBuilderGetCentralNode(background);
    if (center == nullptr) {
        return;
    }
    const ImGuiWindow* const window = ImGui::FindWindowByName(slot.windowTitle.c_str());
    ImGuiDockNode* const place = window != nullptr ? ImGui::DockBuilderGetNode(window->DockId) : nullptr;
    const bool isLoose =
        window != nullptr && (place == nullptr || ImGui::DockNodeGetRootNode(place)->ID != background);
    ImGui::SetNextWindowDockID(center->ID, isLoose ? ImGuiCond_Always : ImGuiCond_FirstUseEver);
}

void ToolPanels::DrawWindows(ImGuiID background) {
    for (Slot& slot : Filled()) {
        slot.drawn = false;
        if (!slot.open) {
            continue;
        }
        ImGuiWindowFlags flags = ImGuiWindowFlags_None;
        if (slot.showsScene) {
            flags = ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove;
            KeepDocked(slot, background);
        }
        // Begin says whether the window is seen: a panel in a tab that is not chosen is not drawn.
        if (ImGui::Begin(slot.windowTitle.c_str(), &slot.open, flags)) {
            slot.panel->Draw();
            slot.drawn = true;
        }
        ImGui::End();
    }
}

} // namespace nexum::authoring
