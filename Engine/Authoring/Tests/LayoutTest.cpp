// The arrangement the shell of slice 5 keeps (CA-08): the docking of the windows and which panels are open,
// as a text with a first line of its version and a last line, kept in the memory and in a file through a new
// file next to it, and refused with a warning and the default arrangement when the file is cut, is not UTF-8,
// has no first line or is larger than 1 MiB. The panels are neutral panels of the tests, with nothing of a
// game, and each test writes its files in a folder of its own, inside the build folder, removed at its end.
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <system_error>

#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Authoring/Panel.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Platform/FileBytes.hpp"
#include "Nexum/Platform/Window.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/TestSupport/OutputFolder.hpp"
#include "Nexum/TestSupport/Utf8Path.hpp"
#include "Nexum/Time/Seconds.hpp"

using nexum::authoring::Panel;
using nexum::authoring::PanelEntry;
using nexum::authoring::PanelSide;
using nexum::authoring::ToolShell;
using nexum::core::Result;
using nexum::debug::Logger;
using nexum::debug::LogLevel;
using nexum::platform::PixelSize;
using nexum::test_support::MemoryLogSink;
using nexum::test_support::Utf8;
using nexum::time::Seconds;

namespace {

constexpr PixelSize kTarget{.width = 640, .height = 480};
constexpr float kTargetWidth = 640.0F;
constexpr Seconds kFrameTime{1.0 / 60.0};
// The background takes the place under the menu from the second frame on.
constexpr int kSettledFrames = 3;

constexpr std::string_view kFirstLine = "; Nexum authoring layout, version 1";
constexpr std::string_view kLastLine = "; end of the Nexum authoring layout";

// What a panel of the tests saw of its window the last time it drew.
struct PanelSight {
    int draws = 0;
    ImVec2 corner{0.0F, 0.0F};
    ImVec2 size{0.0F, 0.0F};
    bool docked = false;
};

// A neutral panel: it writes a line and keeps what it saw of its window.
class SightPanel final : public Panel {
public:
    explicit SightPanel(PanelSight& sight) : m_sight(&sight) {}

    void Draw() override {
        ImGui::TextUnformatted("A panel of the tests");
        ++m_sight->draws;
        m_sight->corner = ImGui::GetWindowPos();
        m_sight->size = ImGui::GetWindowSize();
        m_sight->docked = ImGui::IsWindowDocked();
    }

private:
    PanelSight* m_sight;
};

// The three panels of the tests, one on each side of the default arrangement.
struct Sights {
    PanelSight left;
    PanelSight right;
    PanelSight bottom;
};

constexpr std::string_view kLeftPanel = "Test Panel A";
constexpr std::string_view kRightPanel = "Test Panel B";
constexpr std::string_view kBottomPanel = "Test Panel C";

struct ShellFixture {
    MemoryLogSink sink;
    Logger log{sink};
    ToolShell shell{log};
    Sights sights;

    // The three panels, each on the side its name says, or with the sides turned around, so the default
    // arrangement of this shell puts them elsewhere.
    explicit ShellFixture(bool sidesTurned = false) {
        Add(kLeftPanel, sidesTurned ? PanelSide::Right : PanelSide::Left, sights.left);
        Add(kRightPanel, sidesTurned ? PanelSide::Bottom : PanelSide::Right, sights.right);
        Add(kBottomPanel, sidesTurned ? PanelSide::Left : PanelSide::Bottom, sights.bottom);
    }

    void Add(std::string_view name, PanelSide side, PanelSight& sight) {
        const Result<void> added = shell.AddPanel(PanelEntry{.name = name, .title = name, .side = side},
                                                  std::make_unique<SightPanel>(sight));
        REQUIRE_MESSAGE(added.has_value(), (added ? "" : added.error().message));
    }

    void Frames(int count) {
        for (int frame = 0; frame < count; ++frame) {
            shell.BeginFrame(kTarget, kFrameTime);
            shell.DrawTools();
            shell.EndFrame();
        }
    }

    // The last entry of the log, after the mark of the shell.
    [[nodiscard]] const MemoryLogSink::Entry& LastEntry() const {
        REQUIRE(sink.Entries().size() > 1);
        return sink.Entries().back();
    }
};

// A folder of its own for the files of a test, inside the build folder of the tests, removed at the end of
// the test, even when it fails.
class TestFolder {
public:
    explicit TestFolder(std::string_view name)
        : m_path(nexum::test_support::FreshFolder("layout_test_output", name)) {}
    TestFolder(const TestFolder&) = delete;
    TestFolder& operator=(const TestFolder&) = delete;
    TestFolder(TestFolder&&) = delete;
    TestFolder& operator=(TestFolder&&) = delete;
    ~TestFolder() {
        std::error_code ignored;
        std::filesystem::remove_all(m_path, ignored);
        // The folder of the group too, which remove takes away only when it is empty.
        std::filesystem::remove(m_path.parent_path(), ignored);
    }

    [[nodiscard]] const std::filesystem::path& Path() const noexcept { return m_path; }
    [[nodiscard]] std::filesystem::path LayoutFile() const { return m_path / ToolShell::kLayoutFileName; }

private:
    std::filesystem::path m_path;
};

void WriteText(const std::filesystem::path& file, std::string_view text) {
    const auto written = nexum::platform::WriteFileBytes(file, std::as_bytes(std::span(text)));
    REQUIRE_MESSAGE(written.has_value(), (written ? "" : written.error().message));
}

// Within a pixel, as ImGui rounds the sizes of the places where windows dock.
[[nodiscard]] bool Near(float actual, float expected) {
    return std::abs(actual - expected) <= 1.0F;
}

[[nodiscard]] bool SamePlace(const PanelSight& actual, const PanelSight& expected) {
    return Near(actual.corner.x, expected.corner.x) && Near(actual.corner.y, expected.corner.y) &&
           Near(actual.size.x, expected.size.x) && Near(actual.size.y, expected.size.y);
}

// The default arrangement of a shell whose panels are each on the side their names say: docked, the left one
// at the left edge, the right one at the right edge and the bottom one between them.
void CheckDefaultArrangement(const ShellFixture& fixture) {
    const Sights& sights = fixture.sights;
    REQUIRE(sights.left.draws > 0);
    REQUIRE(sights.right.draws > 0);
    REQUIRE(sights.bottom.draws > 0);
    CHECK(sights.left.docked);
    CHECK(sights.right.docked);
    CHECK(sights.bottom.docked);
    CHECK(Near(sights.left.corner.x, 0.0F));
    CHECK(Near(sights.right.corner.x + sights.right.size.x, kTargetWidth));
    CHECK(sights.bottom.corner.x > sights.left.corner.x + 1.0F);
    CHECK(sights.bottom.corner.x + sights.bottom.size.x < sights.right.corner.x + 1.0F);
    CHECK(fixture.shell.IsPanelOpen(kLeftPanel));
    CHECK(fixture.shell.IsPanelOpen(kRightPanel));
    CHECK(fixture.shell.IsPanelOpen(kBottomPanel));
}

// The arrangement of a shell with the three panels in the default arrangement, closed or not.
[[nodiscard]] std::string KeptLayout() {
    ShellFixture fixture;
    fixture.Frames(kSettledFrames);
    return fixture.shell.LayoutText();
}

// Replaces the one place of `from` in the text.
[[nodiscard]] std::string Replaced(std::string text, std::string_view from, std::string_view to) {
    const std::size_t at = text.find(from);
    REQUIRE(at != std::string::npos);
    REQUIRE(text.find(from, at + 1) == std::string::npos);
    return text.replace(at, from.size(), to);
}

void CheckWarnedDefault(ShellFixture& fixture, std::string_view reason) {
    const MemoryLogSink::Entry& warning = fixture.LastEntry();
    CHECK(warning.level == LogLevel::Warning);
    CHECK(warning.category == "authoring");
    CHECK(warning.message == "the tools open in the default arrangement: " + std::string(reason));
    fixture.Frames(kSettledFrames);
    CheckDefaultArrangement(fixture);
}

} // namespace

TEST_CASE(
    "[0005-CA-08] the arrangement is a text with the first line of its version, the docking of ImGui, the "
    "panels open and a last line") {
    ShellFixture fixture;
    fixture.Frames(kSettledFrames);
    const std::string layout = fixture.shell.LayoutText();
    INFO("the arrangement:\n", layout);

    CHECK(layout.starts_with(std::string(kFirstLine) + "\n"));
    CHECK(layout.ends_with("\n" + std::string(kLastLine) + "\n"));
    CHECK(layout.find("[Docking][Data]\n") != std::string::npos);
    // ImGui keeps each window by the fixed name of its panel, after "###", whatever the text of its title.
    CHECK(layout.find("[Window][Test Panel A]\n") != std::string::npos);
    CHECK(layout.find("[Nexum Panel][Test Panel A]\nOpen=1\n") != std::string::npos);
    CHECK(layout.find("[Nexum Panel][Test Panel B]\nOpen=1\n") != std::string::npos);
    CHECK(layout.find("[Nexum Panel][Test Panel C]\nOpen=1\n") != std::string::npos);
    // No date of the clock: the same arrangement is the same text on any day.
    CHECK(layout.find("LastUsed=") == std::string::npos);
}

TEST_CASE(
    "[0005-CA-08] another shell takes the kept arrangement in the memory, with the docking and the closed "
    "panels, instead of its own default one") {
    ShellFixture first;
    first.Frames(kSettledFrames);
    std::string layout = first.shell.LayoutText();
    layout =
        Replaced(layout, "[Nexum Panel][Test Panel C]\nOpen=1\n", "[Nexum Panel][Test Panel C]\nOpen=0\n");

    // The second shell declares other sides, so only the kept arrangement puts its panels where the first had
    // them.
    ShellFixture second(true);
    const Result<void> taken = second.shell.TakeLayout(layout);
    REQUIRE_MESSAGE(taken.has_value(), (taken ? "" : taken.error().message));
    CHECK(second.shell.IsPanelOpen(kLeftPanel));
    CHECK(second.shell.IsPanelOpen(kRightPanel));
    CHECK_FALSE(second.shell.IsPanelOpen(kBottomPanel));
    second.Frames(kSettledFrames);
    CHECK(second.sights.left.docked);
    CHECK(second.sights.right.docked);
    CHECK(SamePlace(second.sights.left, first.sights.left));
    CHECK(SamePlace(second.sights.right, first.sights.right));
    CHECK(second.sights.bottom.draws == 0);

    // The second shell keeps the closed panel closed.
    const std::string again = second.shell.LayoutText();
    CHECK(again.find("[Nexum Panel][Test Panel C]\nOpen=0\n") != std::string::npos);
    CHECK(again.find("[Nexum Panel][Test Panel A]\nOpen=1\n") != std::string::npos);
}

TEST_CASE(
    "[0005-CA-08] the arrangement is written to its file through a new file, and the next shell reads it") {
    const TestFolder folder("round_trip");
    ShellFixture first;
    first.Frames(kSettledFrames);
    first.shell.WriteLayout(folder.Path());
    const MemoryLogSink::Entry& kept = first.LastEntry();
    CHECK(kept.level == LogLevel::Info);
    CHECK(kept.message == "the arrangement of the tools was kept in authoring-layout.ini");
    std::filesystem::path newFile = folder.LayoutFile();
    newFile += ".new";
    CHECK_FALSE(std::filesystem::exists(newFile));
    const auto bytes = nexum::platform::ReadFileBytes(folder.LayoutFile(), ToolShell::kMaxLayoutBytes);
    REQUIRE_MESSAGE(bytes.has_value(), (bytes ? "" : bytes.error().message));
    std::string written(bytes->size(), '\0');
    std::ranges::transform(*bytes, written.begin(), [](std::byte unit) { return static_cast<char>(unit); });
    CHECK(written == first.shell.LayoutText());

    ShellFixture second(true);
    second.shell.ReadLayout(folder.Path());
    const MemoryLogSink::Entry& read = second.LastEntry();
    CHECK(read.level == LogLevel::Info);
    CHECK(read.message == "the tools open in the arrangement of authoring-layout.ini");
    second.Frames(kSettledFrames);
    CHECK(SamePlace(second.sights.left, first.sights.left));
    CHECK(SamePlace(second.sights.right, first.sights.right));
    CHECK(SamePlace(second.sights.bottom, first.sights.bottom));
}

TEST_CASE(
    "[0005-CA-08] without the file, the shell opens in the default arrangement and writes nothing in the "
    "log") {
    const TestFolder folder("missing");
    ShellFixture fixture;
    fixture.shell.ReadLayout(folder.Path());
    CHECK(fixture.sink.Entries().size() == 1);
    fixture.Frames(kSettledFrames);
    CheckDefaultArrangement(fixture);
    // Writing into a folder that does not exist is a warning with the reason, and nothing more.
    const std::filesystem::path missing = folder.Path() / "missing";
    fixture.shell.WriteLayout(missing);
    const MemoryLogSink::Entry& warning = fixture.LastEntry();
    CHECK(warning.level == LogLevel::Warning);
    std::filesystem::path newFile = missing / ToolShell::kLayoutFileName;
    newFile += ".new";
    CHECK(warning.message.starts_with("the arrangement of the tools was not kept: could not write the file " +
                                      Utf8(newFile) + ": "));
    CHECK_FALSE(std::filesystem::exists(missing));
}

TEST_CASE("[0005-CA-08] a cut file, one that is not UTF-8 and one without the first line leave the default "
          "arrangement, with a warning and the reason") {
    const std::string kept = KeptLayout();
    REQUIRE(kept.size() > 200);

    SUBCASE("a file cut in the middle") {
        const TestFolder folder("cut");
        WriteText(folder.LayoutFile(), std::string_view(kept).substr(0, kept.size() / 2));
        ShellFixture fixture;
        fixture.shell.ReadLayout(folder.Path());
        CheckWarnedDefault(fixture,
                           "authoring-layout.ini was left out, because the arrangement is cut: it does not "
                           "end with the line \"; end of the Nexum authoring layout\"");
    }
    SUBCASE("a file cut inside its first line") {
        const TestFolder folder("cut_first_line");
        WriteText(folder.LayoutFile(), std::string_view(kept).substr(0, 10));
        ShellFixture fixture;
        fixture.shell.ReadLayout(folder.Path());
        CheckWarnedDefault(fixture,
                           "authoring-layout.ini was left out, because the arrangement does not start "
                           "with the line \"; Nexum authoring layout, version 1\"");
    }
    SUBCASE("a file with a byte that is not UTF-8") {
        const TestFolder folder("not_utf8");
        std::string damaged = kept;
        const std::size_t at = kept.size() / 2;
        damaged[at] = '\xFF';
        WriteText(folder.LayoutFile(), damaged);
        ShellFixture fixture;
        fixture.shell.ReadLayout(folder.Path());
        CheckWarnedDefault(fixture,
                           "authoring-layout.ini was left out, because the arrangement is not UTF-8 at "
                           "its byte " +
                               std::to_string(at));
    }
    SUBCASE("a file without the first line") {
        const TestFolder folder("no_first_line");
        WriteText(folder.LayoutFile(), std::string_view(kept).substr(kFirstLine.size() + 1));
        ShellFixture fixture;
        fixture.shell.ReadLayout(folder.Path());
        CheckWarnedDefault(fixture,
                           "authoring-layout.ini was left out, because the arrangement does not start "
                           "with the line \"; Nexum authoring layout, version 1\"");
    }
    SUBCASE("a file of another version") {
        const TestFolder folder("other_version");
        WriteText(folder.LayoutFile(), Replaced(kept, "version 1\n", "version 2\n"));
        ShellFixture fixture;
        fixture.shell.ReadLayout(folder.Path());
        CheckWarnedDefault(fixture,
                           "authoring-layout.ini was left out, because the arrangement does not start "
                           "with the line \"; Nexum authoring layout, version 1\"");
    }
}

TEST_CASE(
    "[0005-CA-08] a file larger than 1 MiB is refused before it is read, with a warning and the default "
    "arrangement") {
    static_assert(ToolShell::kMaxLayoutBytes == 1024 * 1024);
    const TestFolder folder("too_large");
    const std::string kept = KeptLayout();
    // A kept arrangement, made larger with lines of comments before its last line.
    std::string large = kept.substr(0, kept.size() - kLastLine.size() - 1);
    while (large.size() + kLastLine.size() + 1 <= ToolShell::kMaxLayoutBytes) {
        large += "; a line of comments\n";
    }
    large += kLastLine;
    large += '\n';
    REQUIRE(large.size() > ToolShell::kMaxLayoutBytes);
    WriteText(folder.LayoutFile(), large);

    ShellFixture fixture;
    fixture.shell.ReadLayout(folder.Path());
    CheckWarnedDefault(fixture, "the file " + Utf8(folder.LayoutFile()) + " has " +
                                    std::to_string(large.size()) + " bytes, more than the limit of 1048576");
}

TEST_CASE(
    "[0005-CA-08] an arrangement of exactly 1 MiB is taken, and one byte more is refused with the reason") {
    const std::string kept = KeptLayout();
    std::string exact = kept.substr(0, kept.size() - kLastLine.size() - 1);
    const std::size_t room = ToolShell::kMaxLayoutBytes - exact.size() - kLastLine.size() - 1;
    // One line of comments that fills the room, with its line feed.
    exact += "; ";
    exact += std::string(room - 3, 'x');
    exact += '\n';
    exact += kLastLine;
    exact += '\n';
    REQUIRE(exact.size() == ToolShell::kMaxLayoutBytes);

    {
        ShellFixture fixture(true);
        const Result<void> taken = fixture.shell.TakeLayout(exact);
        CHECK_MESSAGE(taken.has_value(), (taken ? "" : taken.error().message));
    }
    ShellFixture fixture;
    const Result<void> refused = fixture.shell.TakeLayout(Replaced(exact, "; xx", "; xxx"));
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().message == "the arrangement has 1048577 bytes, more than the limit of 1048576");
    fixture.Frames(kSettledFrames);
    CheckDefaultArrangement(fixture);
}

TEST_CASE(
    "[0005-CA-08] the lines of a text editor of Windows are taken, and the panels the text does not name "
    "keep their state") {
    std::string layout = KeptLayout();
    // Only the left panel stays in the section of the panels, closed, and a panel the shell does not have is
    // left out.
    layout =
        Replaced(layout, "[Nexum Panel][Test Panel A]\nOpen=1\n", "[Nexum Panel][Test Panel A]\nOpen=0\n");
    layout =
        Replaced(layout, "[Nexum Panel][Test Panel B]\nOpen=1\n", "[Nexum Panel][Other Panel]\nOpen=0\n");
    layout = Replaced(layout, "[Nexum Panel][Test Panel C]\nOpen=1\n", "");
    std::string windows;
    for (const char letter : layout) {
        if (letter == '\n') {
            windows += '\r';
        }
        windows += letter;
    }

    ShellFixture fixture;
    const Result<void> taken = fixture.shell.TakeLayout(windows);
    REQUIRE_MESSAGE(taken.has_value(), (taken ? "" : taken.error().message));
    CHECK_FALSE(fixture.shell.IsPanelOpen(kLeftPanel));
    CHECK(fixture.shell.IsPanelOpen(kRightPanel));
    CHECK(fixture.shell.IsPanelOpen(kBottomPanel));
    fixture.Frames(kSettledFrames);
    CHECK(fixture.sights.left.draws == 0);
    CHECK(fixture.sights.right.docked);
    CHECK(Near(fixture.sights.right.corner.x + fixture.sights.right.size.x, kTargetWidth));
}

TEST_CASE("[0005-CA-08] an arrangement given after the first frame is refused, and its file is not read") {
    const TestFolder folder("late");
    WriteText(folder.LayoutFile(), KeptLayout());
    ShellFixture fixture;
    fixture.Frames(1);

    const Result<void> taken = fixture.shell.TakeLayout(KeptLayout());
    REQUIRE_FALSE(taken.has_value());
    CHECK(taken.error().message ==
          "the arrangement comes after the first frame of the shell, which arranged the panels already");
    fixture.shell.ReadLayout(folder.Path());
    const MemoryLogSink::Entry& warning = fixture.LastEntry();
    CHECK(warning.level == LogLevel::Warning);
    CHECK(warning.message ==
          "the tools open in the default arrangement: authoring-layout.ini was not read, "
          "because the arrangement comes after the first frame of the shell, which arranged "
          "the panels already");
}
