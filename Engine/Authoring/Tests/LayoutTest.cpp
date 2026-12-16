// The arrangement the shell of slice 5 keeps (CA-08): the docking of the windows and which panels are open,
// as a text with a first line of its version and a last line with the SHA-256 of the settings, kept in the
// memory and in a file through a new file next to it, and refused with a warning and the default arrangement
// when the file is cut, is not UTF-8, has no first line, was changed after the shell wrote it or is larger
// than 1 MiB. The panels are neutral panels of the tests, with nothing of a game, and each test writes its
// files in a folder of its own, inside the build folder, removed at its end.
#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <system_error>

#include "Nexum/Authoring/Panel.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Sha256.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Platform/FileBytes.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/TestSupport/OutputFolder.hpp"
#include "Nexum/TestSupport/Utf8Path.hpp"
#include "ShellFixture.hpp"

using nexum::authoring::PanelSide;
using nexum::authoring::ToolShell;
using nexum::authoring_tests::kTargetWidth;
using nexum::authoring_tests::Near;
using nexum::authoring_tests::ShellFixture;
using nexum::authoring_tests::WindowSight;
using nexum::core::Result;
using nexum::debug::LogLevel;
using nexum::test_support::MemoryLogSink;
using nexum::test_support::Utf8;

namespace {

// The background takes the place under the menu from the second frame on.
constexpr int kSettledFrames = 3;

constexpr std::string_view kFirstLine = "; Nexum authoring layout, version 2";
// The last line is this start and the SHA-256 of the settings before it, as 64 lowercase hexadecimal digits.
constexpr std::string_view kLastLineStart = "; end of the Nexum authoring layout, sha256 ";
constexpr std::size_t kLastLineSize = kLastLineStart.size() + 64 + 1;

// The three panels of the tests, one on each side of the default arrangement.
struct Sights {
    WindowSight left;
    WindowSight right;
    WindowSight bottom;
};

constexpr std::string_view kLeftPanel = "Test Panel A";
constexpr std::string_view kRightPanel = "Test Panel B";
constexpr std::string_view kBottomPanel = "Test Panel C";

struct LayoutFixture : ShellFixture {
    Sights sights;

    // The three panels, each on the side its name says, or with the sides turned around, so the default
    // arrangement of this shell puts them elsewhere.
    explicit LayoutFixture(bool sidesTurned = false) {
        Add(kLeftPanel, sidesTurned ? PanelSide::Right : PanelSide::Left, sights.left);
        Add(kRightPanel, sidesTurned ? PanelSide::Bottom : PanelSide::Right, sights.right);
        Add(kBottomPanel, sidesTurned ? PanelSide::Left : PanelSide::Bottom, sights.bottom);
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

[[nodiscard]] bool SamePlace(const WindowSight& actual, const WindowSight& expected) {
    return Near(actual.corner.x, expected.corner.x) && Near(actual.corner.y, expected.corner.y) &&
           Near(actual.size.x, expected.size.x) && Near(actual.size.y, expected.size.y);
}

// The default arrangement of a shell whose panels are each on the side their names say: docked, the left one
// at the left edge, the right one at the right edge and the bottom one between them.
void CheckDefaultArrangement(const LayoutFixture& fixture) {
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
    LayoutFixture fixture;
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

// The SHA-256 of a text, as 64 lowercase hexadecimal digits, computed here from its bytes.
[[nodiscard]] std::string SumOf(std::string_view text) {
    return nexum::core::ToString(nexum::core::Sha256Of(std::as_bytes(std::span(text.data(), text.size()))));
}

// An arrangement without its last line: the first line and the settings of ImGui.
[[nodiscard]] std::string BodyOf(std::string_view layout) {
    REQUIRE(layout.ends_with('\n'));
    const std::size_t lastLine = layout.rfind('\n', layout.size() - 2) + 1;
    REQUIRE(layout.substr(lastLine).starts_with(kLastLineStart));
    return std::string(layout.substr(0, lastLine));
}

// The settings of ImGui of an arrangement, between its first and its last line.
[[nodiscard]] std::string SettingsIn(std::string_view layout) {
    REQUIRE(layout.starts_with(std::string(kFirstLine) + "\n"));
    return BodyOf(layout).substr(kFirstLine.size() + 1);
}

// The arrangement of a body whose settings were changed, with the last line written for them, as the shell
// writes it.
[[nodiscard]] std::string Sealed(std::string_view body) {
    REQUIRE(body.starts_with(std::string(kFirstLine) + "\n"));
    REQUIRE(body.ends_with('\n'));
    return std::string(body) + std::string(kLastLineStart) + SumOf(body.substr(kFirstLine.size() + 1)) + "\n";
}

void CheckWarnedDefault(LayoutFixture& fixture, std::string_view reason) {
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
    "panels open and a last line with the SHA-256 of the settings") {
    LayoutFixture fixture;
    fixture.Frames(kSettledFrames);
    const std::string layout = fixture.shell.LayoutText();
    INFO("the arrangement:\n", layout);

    CHECK(layout.starts_with(std::string(kFirstLine) + "\n"));
    const std::string settings = SettingsIn(layout);
    CHECK(layout.ends_with("\n" + std::string(kLastLineStart) + SumOf(settings) + "\n"));
    CHECK(layout.size() == kFirstLine.size() + 1 + settings.size() + kLastLineSize);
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
    LayoutFixture first;
    first.Frames(kSettledFrames);
    std::string layout = first.shell.LayoutText();
    layout = Sealed(BodyOf(
        Replaced(layout, "[Nexum Panel][Test Panel C]\nOpen=1\n", "[Nexum Panel][Test Panel C]\nOpen=0\n")));

    // The second shell declares other sides, so only the kept arrangement puts its panels where the first had
    // them.
    LayoutFixture second(true);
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
    LayoutFixture first;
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

    LayoutFixture second(true);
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
    LayoutFixture fixture;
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
    // The warning names the file only by its name: the folder of the program has the name of the account of
    // the user, and neither the shell nor the reason of the system shows it.
    CHECK(warning.message.starts_with(
        "the arrangement of the tools was not kept: could not write the file authoring-layout.ini.new: "));
    CHECK(warning.message.find(Utf8(folder.Path())) == std::string::npos);
    CHECK(warning.message.find(Utf8(newFile)) == std::string::npos);
    CHECK_FALSE(std::filesystem::exists(missing));
}

TEST_CASE("[0005-CA-08] a cut file, one that is not UTF-8 and one without the first line leave the default "
          "arrangement, with a warning and the reason") {
    const std::string kept = KeptLayout();
    REQUIRE(kept.size() > 200);

    SUBCASE("a file cut in the middle") {
        const TestFolder folder("cut");
        WriteText(folder.LayoutFile(), std::string_view(kept).substr(0, kept.size() / 2));
        LayoutFixture fixture;
        fixture.shell.ReadLayout(folder.Path());
        CheckWarnedDefault(fixture,
                           "authoring-layout.ini was left out, because the arrangement is cut: it does "
                           "not end with the line \"; end of the Nexum authoring layout, sha256 \" "
                           "and the 64 lowercase hexadecimal digits of its sum");
    }
    SUBCASE("a file cut inside the sum of its last line") {
        const TestFolder folder("cut_sum");
        WriteText(folder.LayoutFile(), std::string_view(kept).substr(0, kept.size() - 2));
        LayoutFixture fixture;
        fixture.shell.ReadLayout(folder.Path());
        CheckWarnedDefault(fixture,
                           "authoring-layout.ini was left out, because the arrangement is cut: it does "
                           "not end with the line \"; end of the Nexum authoring layout, sha256 \" "
                           "and the 64 lowercase hexadecimal digits of its sum");
    }
    SUBCASE("a file cut inside its first line") {
        const TestFolder folder("cut_first_line");
        WriteText(folder.LayoutFile(), std::string_view(kept).substr(0, 10));
        LayoutFixture fixture;
        fixture.shell.ReadLayout(folder.Path());
        CheckWarnedDefault(fixture,
                           "authoring-layout.ini was left out, because the arrangement does not start "
                           "with the line \"; Nexum authoring layout, version 2\"");
    }
    SUBCASE("a file with a byte that is not UTF-8") {
        const TestFolder folder("not_utf8");
        std::string damaged = kept;
        const std::size_t at = kept.size() / 2;
        damaged[at] = '\xFF';
        WriteText(folder.LayoutFile(), damaged);
        LayoutFixture fixture;
        fixture.shell.ReadLayout(folder.Path());
        CheckWarnedDefault(fixture,
                           "authoring-layout.ini was left out, because the arrangement is not UTF-8 at "
                           "its byte " +
                               std::to_string(at));
    }
    SUBCASE("a file without the first line") {
        const TestFolder folder("no_first_line");
        WriteText(folder.LayoutFile(), std::string_view(kept).substr(kFirstLine.size() + 1));
        LayoutFixture fixture;
        fixture.shell.ReadLayout(folder.Path());
        CheckWarnedDefault(fixture,
                           "authoring-layout.ini was left out, because the arrangement does not start "
                           "with the line \"; Nexum authoring layout, version 2\"");
    }
    SUBCASE("a file of another version") {
        const TestFolder folder("other_version");
        WriteText(folder.LayoutFile(), Replaced(kept, "version 2\n", "version 3\n"));
        LayoutFixture fixture;
        fixture.shell.ReadLayout(folder.Path());
        CheckWarnedDefault(fixture,
                           "authoring-layout.ini was left out, because the arrangement does not start "
                           "with the line \"; Nexum authoring layout, version 2\"");
    }
    SUBCASE("a file of version 1, before the sum, as slice 5 wrote it before its review") {
        const TestFolder folder("version_1");
        std::string old = Replaced(BodyOf(kept), "version 2\n", "version 1\n");
        old += "; end of the Nexum authoring layout\n";
        WriteText(folder.LayoutFile(), old);
        LayoutFixture fixture;
        fixture.shell.ReadLayout(folder.Path());
        CheckWarnedDefault(fixture,
                           "authoring-layout.ini was left out, because the arrangement does not start "
                           "with the line \"; Nexum authoring layout, version 2\"");
    }
}

TEST_CASE(
    "[0005-CA-08] a file changed after the shell wrote it leaves the default arrangement, with a warning and "
    "the reason, so ImGui reads only the settings it wrote") {
    const std::string kept = KeptLayout();
    const std::string keptSum = SumOf(SettingsIn(kept));
    const auto checkRefused = [&keptSum](const std::string& changed, std::string_view name) {
        const TestFolder folder(name);
        WriteText(folder.LayoutFile(), changed);
        LayoutFixture fixture;
        fixture.shell.ReadLayout(folder.Path());
        CheckWarnedDefault(fixture, "authoring-layout.ini was left out, because the arrangement was changed "
                                    "after the shell wrote it: its settings have the sum " +
                                        SumOf(SettingsIn(changed)) + ", and its last line says " + keptSum);
    };

    SUBCASE("a node of the docking that is its own parent, which stops ImGui when it reads it") {
        const std::string docking = "[Docking][Data]\n";
        checkRefused(
            Replaced(kept, docking, docking + "DockNode ID=0x00000001 Parent=0x00000001 SizeRef=1,1\n"),
            "own_parent");
    }
    SUBCASE("a window with a place and a size far outside the target") {
        checkRefused(Replaced(kept, "[Window][Test Panel A]\n",
                              "[Window][Test Panel A]\nPos=-2147483648,2147483647\nSize=99999999,-5\n"),
                     "far_window");
    }
    SUBCASE("a panel closed by hand") {
        checkRefused(
            Replaced(kept, "[Nexum Panel][Test Panel C]\nOpen=1\n", "[Nexum Panel][Test Panel C]\nOpen=0\n"),
            "closed_by_hand");
    }
}

TEST_CASE(
    "[0005-CA-08] a file larger than 1 MiB is refused before it is read, with a warning and the default "
    "arrangement") {
    static_assert(ToolShell::kMaxLayoutBytes == 1024 * 1024);
    const TestFolder folder("too_large");
    // A kept arrangement, made larger with lines of comments before its last line.
    std::string large = BodyOf(KeptLayout());
    while (large.size() + kLastLineSize <= ToolShell::kMaxLayoutBytes) {
        large += "; a line of comments\n";
    }
    large = Sealed(large);
    REQUIRE(large.size() > ToolShell::kMaxLayoutBytes);
    WriteText(folder.LayoutFile(), large);

    LayoutFixture fixture;
    fixture.shell.ReadLayout(folder.Path());
    CheckWarnedDefault(fixture, "the file authoring-layout.ini has " + std::to_string(large.size()) +
                                    " bytes, more than the limit of 1048576");
}

TEST_CASE(
    "[0005-CA-08] an arrangement of exactly 1 MiB is taken, and one byte more is refused with the reason") {
    std::string exact = BodyOf(KeptLayout());
    const std::size_t room = ToolShell::kMaxLayoutBytes - exact.size() - kLastLineSize;
    // One line of comments that fills the room, with its line feed.
    exact += "; ";
    exact += std::string(room - 3, 'x');
    exact += '\n';
    exact = Sealed(exact);
    REQUIRE(exact.size() == ToolShell::kMaxLayoutBytes);

    {
        LayoutFixture fixture(true);
        const Result<void> taken = fixture.shell.TakeLayout(exact);
        CHECK_MESSAGE(taken.has_value(), (taken ? "" : taken.error().message));
    }
    LayoutFixture fixture;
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
    // The sum of the last line does not see the carriage returns, so it is written before them.
    layout = Sealed(BodyOf(layout));
    std::string windows;
    for (const char letter : layout) {
        if (letter == '\n') {
            windows += '\r';
        }
        windows += letter;
    }

    LayoutFixture fixture;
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
    LayoutFixture fixture;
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
