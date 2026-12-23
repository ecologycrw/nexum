// Fuzz target of the arrangement the shell of slice 5 keeps (cmake/NexumFuzzing.cmake, CA-08): any text given
// to a shell before its first frame is taken or refused with the reason, never a crash, and the frames after
// it draw the tools either way. The arrangement the shell gives back after them is taken by another shell, so
// a file the program writes is always one it reads. libFuzzer sees the two sums that the shell compares, so
// it also writes the right one, and a changed docking gets past the sum, as the hour of fuzzing of M1 showed
// (CA-13 of slice 7). The seeds have the arrangement kept by a shell with the three neutral panels of the
// tests, the same as here, and texts changed from it; those named docking-* have the right sum.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Authoring/Panel.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Platform/Window.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/Time/Seconds.hpp"

namespace {

using nexum::authoring::PanelEntry;
using nexum::authoring::PanelSide;
using nexum::authoring::ToolShell;

constexpr nexum::platform::PixelSize kTarget{.width = 640, .height = 480};
constexpr nexum::time::Seconds kFrameTime{1.0 / 60.0};
// The background takes the place under the menu from the second frame on.
constexpr int kFrames = 3;

// The panels of the tests of the arrangement (LayoutTest.cpp), one on each side of the default arrangement.
constexpr std::array kPanels{
    PanelEntry{.name = "Test Panel A", .title = "Test Panel A", .side = PanelSide::Left},
    PanelEntry{.name = "Test Panel B", .title = "Test Panel B", .side = PanelSide::Right},
    PanelEntry{.name = "Test Panel C", .title = "Test Panel C", .side = PanelSide::Bottom},
};

class LinePanel final : public nexum::authoring::Panel {
public:
    void Draw() override { ImGui::TextUnformatted("A panel of the fuzz target"); }
};

void AddPanels(ToolShell& shell) {
    for (const PanelEntry& entry : kPanels) {
        if (!shell.AddPanel(entry, std::make_unique<LinePanel>())) {
            std::abort();
        }
    }
}

void DrawFrames(ToolShell& shell) {
    for (int frame = 0; frame < kFrames; ++frame) {
        shell.BeginFrame(kTarget, kFrameTime);
        shell.DrawTools();
        shell.EndFrame();
    }
}

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const std::span<const std::uint8_t> bytes(data, size);
    std::string text(bytes.size(), '\0');
    std::ranges::transform(bytes, text.begin(), [](std::uint8_t byte) { return static_cast<char>(byte); });

    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log(sink);
    std::string kept;
    {
        ToolShell shell(log);
        AddPanels(shell);
        const auto taken = shell.TakeLayout(text);
        if (!taken && taken.error().message.empty()) {
            std::abort();
        }
        DrawFrames(shell);
        kept = shell.LayoutText();
    }
    ToolShell next(log);
    AddPanels(next);
    if (!next.TakeLayout(kept)) {
        std::abort();
    }
    DrawFrames(next);
    return 0;
}
