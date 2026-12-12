#include "Nexum/Authoring/ToolShell.hpp"

#include <memory>
#include <string_view>

#include <imgui.h>

#include "GuiMemory.hpp"
#include "Nexum/Core/Assert.hpp"

namespace nexum::authoring {

namespace {

constexpr debug::LogCategory kAuthoringCategory{"authoring"};

// The mark of the shell (CA-03 of slice 5), whose text the top-level CMakeLists.txt sets. Only the
// development build has this module, so the mark is in the bytes of a program only when the shell is, and a
// test of the program checks that the player build does not have it (INV-19).
constexpr std::string_view kShellMark = NEXUM_AUTHORING_SHELL_MARK;

// Destroys a context of ImGui, with all the memory it asked for.
struct DestroyGuiContext {
    void operator()(ImGuiContext* context) const noexcept { ImGui::DestroyContext(context); }
};

} // namespace

struct ToolShell::State {
    std::unique_ptr<ImGuiContext, DestroyGuiContext> context;
};

ToolShell::ToolShell(debug::Logger& log) : m_state(std::make_unique<State>()) {
    // The headers this module was compiled with must be those of the library it links.
    const bool sameLibrary = IMGUI_CHECKVERSION();
    NEXUM_ASSERT(sameLibrary);
    AskGuiMemoryThroughGlobalNew();
    m_state->context.reset(ImGui::CreateContext());
    ImGui::SetCurrentContext(m_state->context.get());
    // ImGui would write the arrangement of its windows to imgui.ini, in the current folder and during the
    // frames, and its log to imgui_log.txt. The shell keeps the arrangement itself, outside the frames
    // (INV-06), in the user folder of the program.
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    log.Info(kAuthoringCategory, kShellMark);
}

ToolShell::ToolShell(ToolShell&& other) noexcept = default;
ToolShell& ToolShell::operator=(ToolShell&& other) noexcept = default;
ToolShell::~ToolShell() = default;

} // namespace nexum::authoring
