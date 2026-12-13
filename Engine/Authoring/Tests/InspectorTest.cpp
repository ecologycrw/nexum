// The one choice of the shell of slice 5 and its Inspector panel (CA-09): kinds of thing of the tests, with
// nothing of a game, each with a neutral inspector or none, chosen through the choice of the shell, which has
// nothing of ImGui. The tests read what the Inspector shows through the log of ImGui to the clipboard, which
// each test keeps instead of the clipboard of the system.
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Authoring/Inspector.hpp"
#include "Nexum/Authoring/Panel.hpp"
#include "Nexum/Authoring/Selection.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Core/Result.hpp"
#include "ShellFixture.hpp"

using nexum::authoring::Inspector;
using nexum::authoring::PanelSide;
using nexum::authoring::Selected;
using nexum::authoring::Selection;
using nexum::authoring::SelectionKind;
using nexum::authoring::ToolShell;
using nexum::authoring_tests::kFrameTime;
using nexum::authoring_tests::kTarget;
using nexum::authoring_tests::kTargetWidth;
using nexum::authoring_tests::Near;
using nexum::authoring_tests::SeeWindow;
using nexum::authoring_tests::ShellFixture;
using nexum::authoring_tests::WindowSight;
using nexum::core::Result;

namespace {

// The background takes the place under the menu from the second frame on.
constexpr int kSettledFrames = 3;

constexpr std::string_view kNothingChosen = "Nada foi escolhido.";
constexpr std::string_view kInspectorLine = "A thing of the tests";

// What a neutral inspector saw: its window, and the value of the last thing it drew.
struct InspectorSight {
    WindowSight window;
    std::uint64_t value = 0;
};

// A neutral inspector: it writes a line and keeps what it saw.
class SightInspector final : public Inspector {
public:
    SightInspector(InspectorSight& sight, const int& frame) : m_sight(&sight), m_frame(&frame) {}

    void Draw(std::uint64_t value) override {
        ImGui::TextUnformatted(kInspectorLine.data(), kInspectorLine.data() + kInspectorLine.size());
        SeeWindow(m_sight->window, *m_frame);
        m_sight->value = value;
    }

private:
    InspectorSight* m_sight;
    const int* m_frame;
};

struct InspectorFixture : ShellFixture {
    // Adds a kind with a neutral inspector that keeps what it saw in `sight`, or with no inspector.
    [[nodiscard]] SelectionKind AddKind(std::string_view title, InspectorSight* sight) {
        std::unique_ptr<Inspector> inspector;
        if (sight != nullptr) {
            inspector = std::make_unique<SightInspector>(*sight, frame);
        }
        Result<SelectionKind> kind = shell.AddSelectionKind(title, std::move(inspector));
        REQUIRE_MESSAGE(kind.has_value(), (kind ? "" : kind.error().message));
        return *kind;
    }
};

template <typename Value>
void CheckRefused(const Result<Value>& result, std::string_view reason) {
    REQUIRE_FALSE(result.has_value());
    CHECK(result.error().message == reason);
}

// The text that ImGui shows in one frame of the tools, through its log to the clipboard. The test keeps the
// text in the place of the clipboard of the system, and gives the clipboard back at the end of the frame.
[[nodiscard]] std::string ShownText(ShellFixture& fixture) {
    std::string shown;
    ++fixture.frame;
    fixture.shell.BeginFrame(kTarget, kFrameTime);
    ImGuiPlatformIO& platform = ImGui::GetPlatformIO();
    const auto systemClipboard = platform.Platform_SetClipboardTextFn;
    void* const systemClipboardData = platform.Platform_ClipboardUserData;
    platform.Platform_ClipboardUserData = &shown;
    platform.Platform_SetClipboardTextFn = [](ImGuiContext* /*context*/, const char* text) {
        *static_cast<std::string*>(ImGui::GetPlatformIO().Platform_ClipboardUserData) = text;
    };
    ImGui::LogToClipboard();
    fixture.shell.DrawTools();
    ImGui::LogFinish();
    platform.Platform_SetClipboardTextFn = systemClipboard;
    platform.Platform_ClipboardUserData = systemClipboardData;
    fixture.shell.EndFrame();
    return shown;
}

[[nodiscard]] bool Shows(std::string_view shown, std::string_view text) {
    return shown.find(text) != std::string_view::npos;
}

} // namespace

TEST_CASE("[0005-CA-09] without a choice, the Inspector of the shell says that nothing was chosen") {
    // A shell without kinds has nothing to choose, and no Inspector.
    ShellFixture plain;
    CHECK_FALSE(plain.shell.IsPanelOpen(ToolShell::kInspectorPanelName));

    InspectorFixture fixture;
    InspectorSight sight;
    static_cast<void>(fixture.AddKind("Test Thing", &sight));
    // The first kind brings the Inspector, a panel like the others, open and kept with the arrangement.
    CHECK(ToolShell::kInspectorPanelName == "Inspector");
    CHECK(fixture.shell.IsPanelOpen("Inspector"));
    CHECK_FALSE(fixture.shell.Choice().Current().has_value());
    fixture.Frames(kSettledFrames);
    CHECK(fixture.shell.LayoutText().find("[Nexum Panel][Inspector]\nOpen=1\n") != std::string::npos);

    const std::string shown = ShownText(fixture);
    INFO("what ImGui shows:\n", shown);
    CHECK(Shows(shown, kNothingChosen));
    CHECK_FALSE(Shows(shown, kInspectorLine));
    CHECK(sight.window.draws == 0);
}

TEST_CASE("[0005-CA-09] a choice of a kind without an inspector says that the kind has none") {
    InspectorFixture fixture;
    InspectorSight sight;
    static_cast<void>(fixture.AddKind("Test Thing", &sight));
    const SelectionKind bare = fixture.AddKind("Bare Thing", nullptr);
    fixture.Frames(kSettledFrames);

    fixture.shell.Choice().Choose(bare, 5);
    const std::string shown = ShownText(fixture);
    INFO("what ImGui shows:\n", shown);
    CHECK(Shows(shown, "Sem inspetor para \"Bare Thing\"."));
    CHECK_FALSE(Shows(shown, kNothingChosen));
    CHECK_FALSE(Shows(shown, kInspectorLine));
    CHECK(sight.window.draws == 0);
}

TEST_CASE("[0005-CA-09] choosing another thing, of the same kind or of another, replaces the choice before") {
    InspectorFixture fixture;
    InspectorSight first;
    InspectorSight second;
    const SelectionKind firstKind = fixture.AddKind("First Thing", &first);
    const SelectionKind secondKind = fixture.AddKind("Second Thing", &second);
    CHECK(firstKind.Index() == 0);
    CHECK(secondKind.Index() == 1);
    CHECK_FALSE(firstKind == secondKind);

    // The choice is plain state: it changes before the first frame, with nothing of ImGui.
    Selection& choice = fixture.shell.Choice();
    choice.Choose(firstKind, 7);
    std::optional<Selected> current = choice.Current();
    REQUIRE(current.has_value());
    CHECK(current->kind == firstKind);
    CHECK(current->value == 7);
    fixture.Frames(kSettledFrames);
    CHECK(fixture.DrewLast(first.window));
    CHECK(first.value == 7);
    CHECK(second.window.draws == 0);
    // The Inspector is on the right side of the default arrangement.
    CHECK(first.window.docked);
    CHECK(Near(first.window.corner.x + first.window.size.x, kTargetWidth));

    choice.Choose(firstKind, 9);
    fixture.Frame();
    CHECK(fixture.DrewLast(first.window));
    CHECK(first.value == 9);

    choice.Choose(secondKind, 3);
    current = choice.Current();
    REQUIRE(current.has_value());
    CHECK(current->kind == secondKind);
    CHECK(current->value == 3);
    fixture.Frame();
    CHECK(fixture.DrewLast(second.window));
    CHECK(second.value == 3);
    CHECK_FALSE(fixture.DrewLast(first.window));

    choice.Clear();
    CHECK_FALSE(choice.Current().has_value());
    const std::string shown = ShownText(fixture);
    INFO("what ImGui shows:\n", shown);
    CHECK(Shows(shown, kNothingChosen));
    CHECK_FALSE(fixture.DrewLast(first.window));
    CHECK_FALSE(fixture.DrewLast(second.window));
}

TEST_CASE(
    "[0005-CA-09] a kind with an empty title, one beyond 32 and one after the first frame are refused with "
    "the reason") {
    InspectorFixture fixture;
    CheckRefused(fixture.shell.AddSelectionKind("", nullptr), "the title of a kind of selection is empty");
    // A refused first kind brings no Inspector.
    CHECK_FALSE(fixture.shell.IsPanelOpen(ToolShell::kInspectorPanelName));

    static_assert(ToolShell::kMaxSelectionKinds == 32);
    for (int number = 1; number <= 32; ++number) {
        const SelectionKind kind = fixture.AddKind("Kind " + std::to_string(number), nullptr);
        CHECK(kind.Index() == static_cast<std::size_t>(number - 1));
    }
    CheckRefused(fixture.shell.AddSelectionKind("Kind 33", nullptr),
                 "the shell holds at most 32 kinds of selection, so \"Kind 33\" does not fit");
    CHECK(fixture.shell.IsPanelOpen(ToolShell::kInspectorPanelName));

    InspectorFixture late;
    late.Frame();
    CheckRefused(
        late.shell.AddSelectionKind("Late Thing", nullptr),
        "the kind of selection \"Late Thing\" comes after the first frame of the shell: the kinds come "
        "with the panels, before it");
    CHECK_FALSE(late.shell.IsPanelOpen(ToolShell::kInspectorPanelName));
}

TEST_CASE(
    "[0005-CA-09] the Inspector is one of the 32 panels, and a first kind without room for it is refused") {
    ShellFixture full;
    WindowSight sight;
    for (int number = 1; number <= 32; ++number) {
        full.Add("Panel " + std::to_string(number), PanelSide::Bottom, sight);
    }
    CheckRefused(full.shell.AddSelectionKind("Test Thing", nullptr),
                 "the shell holds at most 32 panels, so \"Inspector\" does not fit");
    CHECK_FALSE(full.shell.IsPanelOpen(ToolShell::kInspectorPanelName));

    // No panel of a game takes the name of the Inspector.
    ShellFixture named;
    named.Add("Inspector", PanelSide::Left, sight);
    CheckRefused(named.shell.AddSelectionKind("Test Thing", nullptr),
                 "the shell already has a panel named \"Inspector\"");
}
