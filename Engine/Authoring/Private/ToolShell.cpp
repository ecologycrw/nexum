#include "Nexum/Authoring/ToolShell.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <imgui.h>

#include "ArrangementCheck.hpp"
#include "DockingText.hpp"
#include "DrawBridge.hpp"
#include "GuiMemory.hpp"
#include "InputBridge.hpp"
#include "InspectorPanel.hpp"
#include "LayoutText.hpp"
#include "Nexum/Core/Assert.hpp"
#include "Nexum/Platform/FileBytes.hpp"
#include "ToolPanels.hpp"

namespace nexum::authoring {

namespace {

constexpr debug::LogCategory kAuthoringCategory{"authoring"};

// The mark of the shell (CA-03 of slice 5), whose text the top-level CMakeLists.txt sets. Only the
// development build has this module, so the mark is in the bytes of a program only when the shell is, and a
// test of the program checks that the player build does not have it (INV-19).
constexpr std::string_view kShellMark = NEXUM_AUTHORING_SHELL_MARK;

// Why an arrangement given after the first frame is not taken.
constexpr std::string_view kLateLayout =
    "the arrangement comes after the first frame of the shell, which arranged the panels already";

// ImGui needs time to pass between two frames, and counts it in float: a frame that comes at the same moment
// as the one before counts as the shortest, and a pause longer than the longest counts as the longest.
constexpr time::Seconds kShortestFrame{1.0e-6};
constexpr time::Seconds kLongestFrame{3600.0};

// Destroys a context of ImGui, with all the memory it asked for.
struct DestroyGuiContext {
    void operator()(ImGuiContext* context) const noexcept { ImGui::DestroyContext(context); }
};

// Makes a context of ImGui the current one, as each function of the shell does before it calls ImGui.
ImGuiIO& MakeCurrent(ImGuiContext* context) noexcept {
    NEXUM_ASSERT(context != nullptr);
    ImGui::SetCurrentContext(context);
    return ImGui::GetIO();
}

[[nodiscard]] float FrameSeconds(time::Seconds sincePrevious) noexcept {
    if (!std::isfinite(sincePrevious.count())) {
        return static_cast<float>(kShortestFrame.count());
    }
    return static_cast<float>(std::clamp(sincePrevious, kShortestFrame, kLongestFrame).count());
}

// The reason of a failure to read or write the file of the arrangement, with the file named only by its name.
// The platform names the file by its whole path, as the system may too, and the folder of the program has the
// name of the account of the user, which the log of the shell never shows: a log may be copied into a report.
[[nodiscard]] std::string WithoutFolder(std::string reason, const std::filesystem::path& file,
                                        std::string_view fileName) {
    const std::u8string whole = file.u8string();
    std::string path;
    path.reserve(whole.size());
    std::ranges::transform(whole, std::back_inserter(path),
                           [](char8_t unit) { return static_cast<char>(unit); });
    if (path.empty()) {
        return reason;
    }
    for (std::size_t at = reason.find(path); at != std::string::npos;
         at = reason.find(path, at + fileName.size())) {
        reason.replace(at, path.size(), fileName);
    }
    return reason;
}

} // namespace

static_assert(ToolShell::kMaxPanels == ToolPanels::kCapacity);
static_assert(ToolShell::kMaxSelectionKinds == SelectionKinds::kCapacity);
static_assert(ToolShell::kInspectorPanelName == InspectorPanel::kName);
static_assert(ToolShell::kMaxLayoutBytes == kLayoutLimit);

// The panels come after the context, so they are destroyed before it, and after the choice and the kinds,
// which the Inspector panel reads.
struct ToolShell::State {
    State(debug::Logger& logTo, const ToolArrangement& arrangement)
        : log(&logTo), fileName(arrangement.fileName), panels(arrangement.shares) {}

    debug::Logger* log;
    // The name of the file of the arrangement, which the log says without its folder.
    std::string fileName;
    std::unique_ptr<ImGuiContext, DestroyGuiContext> context;
    HeldModifiers modifiers;
    Selection choice;
    SelectionKinds kinds;
    ToolPanels panels;
    bool framed = false;
};

core::Result<ToolShell> ToolShell::Create(debug::Logger& log, const ToolArrangement& arrangement) {
    if (core::Result<void> checked = CheckArrangement(arrangement); !checked) {
        return tl::unexpected(checked.error());
    }
    return ToolShell(log, arrangement);
}

ToolShell::ToolShell(debug::Logger& log) : ToolShell(log, ToolArrangement{}) {}

ToolShell::ToolShell(debug::Logger& log, const ToolArrangement& arrangement)
    : m_state(std::make_unique<State>(log, arrangement)) {
    // The headers this module was compiled with must be those of the library it links.
    const bool sameLibrary = IMGUI_CHECKVERSION();
    NEXUM_ASSERT(sameLibrary);
    AskGuiMemoryThroughGlobalNew();
    m_state->context.reset(ImGui::CreateContext());
    ImGuiIO& io = MakeCurrent(m_state->context.get());
    // ImGui would write the arrangement of its windows to imgui.ini, in the current folder and during the
    // frames, and its log to imgui_log.txt. The shell keeps the arrangement itself, outside the frames
    // (INV-06), in the user folder of the program.
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    // The kept arrangement has no date of the clock, so the same arrangement is the same text on any day.
    io.ConfigIniSettingsSaveLastUsedDate = false;
    // Whether each panel is open is kept with the arrangement, in a section of the shell. The panels live in
    // the state, which a move of the shell does not move.
    m_state->panels.AddSettingsSection();
    // The windows of the panels dock on the background of the shell (DrawTools).
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    // ImGui asks the drawing of the shell for each texture it needs, such as the atlas of its letters,
    // instead of wanting the atlas built before the first frame: it builds the atlas itself, at the first
    // frame, and makes no texture larger than the store holds.
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    ImGuiPlatformIO& platform = ImGui::GetPlatformIO();
    platform.Renderer_TextureMaxWidth = static_cast<int>(render::TextureStore::kMaxSide);
    platform.Renderer_TextureMaxHeight = static_cast<int>(render::TextureStore::kMaxSide);
    // The overlay takes the vertex offset of each command, so a list of ImGui may pass 65,536 vertices with
    // indices of 16 bits.
    io.BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset;
    log.Info(kAuthoringCategory, kShellMark);
}

ToolShell::ToolShell(ToolShell&& other) noexcept = default;
ToolShell& ToolShell::operator=(ToolShell&& other) noexcept = default;
ToolShell::~ToolShell() = default;

core::Result<void> ToolShell::AddPanel(const PanelEntry& entry, std::unique_ptr<Panel> panel) {
    // The first frame builds the default arrangement with the panels the shell has then.
    if (m_state->framed) {
        return core::MakeError(
            "the panel \"" + std::string(entry.name) +
            "\" comes after the first frame of the shell, which arranged the panels it had");
    }
    return m_state->panels.Add(entry, std::move(panel));
}

bool ToolShell::IsPanelOpen(std::string_view name) const noexcept {
    return m_state->panels.IsOpen(name);
}

bool ToolShell::IsPanelSeen(std::string_view name) const noexcept {
    return m_state->panels.IsSeen(name);
}

void ToolShell::BringToFront(std::string_view name) noexcept {
    m_state->panels.BringToFront(name);
}

core::Result<SelectionKind> ToolShell::AddSelectionKind(std::string_view title,
                                                        std::unique_ptr<Inspector> inspector) {
    // The first kind brings the Inspector, which the first frame arranges with the other panels.
    if (m_state->framed) {
        return core::MakeError("the kind of selection \"" + std::string(title) +
                               "\" comes after the first frame of the shell: the kinds come with the panels, "
                               "before it");
    }
    SelectionKinds& kinds = m_state->kinds;
    if (core::Result<void> room = kinds.CheckRoom(title); !room) {
        return tl::unexpected(room.error());
    }
    if (kinds.Count() == 0) {
        const PanelEntry entry{
            .name = InspectorPanel::kName, .title = InspectorPanel::kTitle, .side = PanelSide::Right};
        if (core::Result<void> added =
                m_state->panels.Add(entry, std::make_unique<InspectorPanel>(m_state->choice, kinds));
            !added) {
            return tl::unexpected(added.error());
        }
    }
    return SelectionKind{kinds.Add(title, std::move(inspector))};
}

Selection& ToolShell::Choice() noexcept {
    return m_state->choice;
}

const Selection& ToolShell::Choice() const noexcept {
    return m_state->choice;
}

std::string ToolShell::LayoutText() {
    MakeCurrent(m_state->context.get());
    std::size_t size = 0;
    const char* const settings = ImGui::SaveIniSettingsToMemory(&size);
    return LayoutOf(std::string_view{settings, size});
}

core::Result<void> ToolShell::TakeLayout(std::string_view text) {
    if (m_state->framed) {
        return core::MakeError(std::string(kLateLayout));
    }
    const core::Result<std::string_view> settings = SettingsOf(text);
    if (!settings) {
        return tl::unexpected(settings.error());
    }
    if (core::Result<void> docking =
            CheckDocking(*settings, ToolPanels::kSettingsSection, ToolPanels::BackgroundId());
        !docking) {
        return docking;
    }
    MakeCurrent(m_state->context.get());
    // Without a size, ImGui would read up to a null byte, which the text does not have.
    if (!settings->empty()) {
        ImGui::LoadIniSettingsFromMemory(settings->data(), settings->size());
    }
    return {};
}

void ToolShell::ReadLayout(const std::filesystem::path& folder) {
    debug::Logger& log = *m_state->log;
    const std::string& fileName = m_state->fileName;
    const std::string defaultLayout = "the tools open in the default arrangement: ";
    if (m_state->framed) {
        log.Warning(kAuthoringCategory,
                    defaultLayout + fileName + " was not read, because " + std::string(kLateLayout));
        return;
    }
    const std::filesystem::path file = folder / fileName;
    std::error_code error;
    if (std::filesystem::status(file, error).type() == std::filesystem::file_type::not_found) {
        return;
    }
    const core::Result<std::vector<std::byte>> bytes = platform::ReadFileBytes(file, kMaxLayoutBytes);
    if (!bytes) {
        log.Warning(kAuthoringCategory, defaultLayout + WithoutFolder(bytes.error().message, file, fileName));
        return;
    }
    std::string text(bytes->size(), '\0');
    std::ranges::transform(*bytes, text.begin(), [](std::byte unit) { return static_cast<char>(unit); });
    if (const core::Result<void> taken = TakeLayout(text); !taken) {
        log.Warning(kAuthoringCategory,
                    defaultLayout + fileName + " was left out, because " + taken.error().message);
        return;
    }
    log.Info(kAuthoringCategory, "the tools open in the arrangement of " + fileName);
}

void ToolShell::WriteLayout(const std::filesystem::path& folder) {
    const std::string text = LayoutText();
    const std::string& fileName = m_state->fileName;
    const std::filesystem::path file = folder / fileName;
    const core::Result<void> written = platform::ReplaceFileBytes(file, std::as_bytes(std::span(text)));
    if (!written) {
        m_state->log->Warning(kAuthoringCategory, "the arrangement of the tools was not kept: " +
                                                      WithoutFolder(written.error().message, file, fileName));
        return;
    }
    m_state->log->Info(kAuthoringCategory, "the arrangement of the tools was kept in " + fileName);
}

EventUse ToolShell::OnEvent(const platform::Event& event) noexcept {
    ImGuiIO& io = MakeCurrent(m_state->context.get());
    GiveToGui(io, event, m_state->modifiers);
    return UseOf(io, event, ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId));
}

bool ToolShell::WantsText() const noexcept {
    return MakeCurrent(m_state->context.get()).WantTextInput;
}

void ToolShell::BeginFrame(platform::PixelSize targetSize, time::Seconds sincePrevious) noexcept {
    ImGuiIO& io = MakeCurrent(m_state->context.get());
    // The pointer comes in pixels of the drawing area, so ImGui draws in pixels too, with a scale of 1.
    io.DisplaySize = ImVec2{static_cast<float>(targetSize.width), static_cast<float>(targetSize.height)};
    io.DeltaTime = FrameSeconds(sincePrevious);
    ImGui::NewFrame();
    m_state->framed = true;
}

void ToolShell::DrawTools() {
    MakeCurrent(m_state->context.get());
    m_state->panels.Draw();
}

std::optional<render::ClipRect> ToolShell::SceneArea() const noexcept {
    return m_state->panels.SceneArea();
}

void ToolShell::EndFrame() noexcept {
    MakeCurrent(m_state->context.get());
    ImGui::EndFrame();
}

core::Result<void> ToolShell::EndFrame(render::TextureStore& textures, render::OverlayList& overlay) {
    MakeCurrent(m_state->context.get());
    ImGui::Render();
    const ImDrawData* const drawData = ImGui::GetDrawData();
    NEXUM_ASSERT(drawData != nullptr);
    overlay.Reset();
    // The textures first, so that each command names the texture of now.
    core::Result<void> drawn = UpdateGuiTextures(ImGui::GetPlatformIO().Textures, textures);
    if (drawn) {
        drawn = FillOverlay(*drawData, textures, overlay);
    }
    if (!drawn) {
        overlay.Reset();
    }
    return drawn;
}

void ToolShell::ReleaseTextures(render::TextureStore& textures) noexcept {
    MakeCurrent(m_state->context.get());
    ReleaseGuiTextures(ImGui::GetPlatformIO().Textures, textures);
}

} // namespace nexum::authoring
