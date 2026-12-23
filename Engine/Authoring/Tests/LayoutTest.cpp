// The arrangement the shell of slice 5 keeps (CA-08): the docking of the windows and which panels are open,
// as a text with a first line of its version and a last line with the SHA-256 of the settings, kept in the
// memory and in a file through a new file next to it, and refused with a warning and the default arrangement
// when the file is cut, is not UTF-8, has no first line, was changed after the shell wrote it, is larger than
// 1 MiB or has a docking that ImGui would not write, even with the right sum. The panels are neutral panels
// of the tests, with nothing of a game, and each test writes its files in a folder of its own, inside the
// build folder, removed at its end. Since slice 8, also the file of each tool, the panels in the center and
// on the lower right side, and the arrangements that the shell wrote before them (CA-11 of slice 8).
#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <system_error>

#include "Nexum/Authoring/Panel.hpp"
#include "Nexum/Authoring/ToolArrangement.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Sha256.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Platform/FileBytes.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/TestSupport/OutputFolder.hpp"
#include "Nexum/TestSupport/Utf8Path.hpp"
#include "ShellFixture.hpp"

using nexum::authoring::kDefaultLayoutFileName;
using nexum::authoring::PanelSide;
using nexum::authoring::ToolArrangement;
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
    [[nodiscard]] std::filesystem::path LayoutFile() const { return m_path / kDefaultLayoutFileName; }

private:
    std::filesystem::path m_path;
};

void WriteText(const std::filesystem::path& file, std::string_view text) {
    const auto written = nexum::platform::WriteFileBytes(file, std::as_bytes(std::span(text)));
    REQUIRE_MESSAGE(written.has_value(), (written ? "" : written.error().message));
}

[[nodiscard]] std::string TextOf(const std::filesystem::path& file) {
    const auto bytes = nexum::platform::ReadFileBytes(file, ToolShell::kMaxLayoutBytes);
    REQUIRE_MESSAGE(bytes.has_value(), (bytes ? "" : bytes.error().message));
    std::string text(bytes->size(), '\0');
    std::ranges::transform(*bytes, text.begin(), [](std::byte unit) { return static_cast<char>(unit); });
    return text;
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

// Replaces the first `from` after the one place of `anchor` in the text.
[[nodiscard]] std::string ReplacedAfter(std::string text, std::string_view anchor, std::string_view from,
                                        std::string_view to) {
    const std::size_t start = text.find(anchor);
    REQUIRE(start != std::string::npos);
    REQUIRE(text.find(anchor, start + 1) == std::string::npos);
    const std::size_t at = text.find(from, start + anchor.size());
    REQUIRE(at != std::string::npos);
    return text.replace(at, from.size(), to);
}

// The number of the line with the one place of `part`, counted from 1.
[[nodiscard]] std::string LineWith(std::string_view text, std::string_view part) {
    const std::size_t at = text.find(part);
    REQUIRE(at != std::string_view::npos);
    REQUIRE(text.find(part, at + 1) == std::string_view::npos);
    return std::to_string(1 + std::ranges::count(text.substr(0, at), '\n'));
}

// An identifier of a node of the docking, as ImGui writes it.
[[nodiscard]] std::string NodeId(std::uint32_t id) {
    constexpr std::string_view kDigits = "0123456789ABCDEF";
    std::string text = "0x";
    for (int shift = 28; shift >= 0; shift -= 4) {
        text += kDigits[(id >> static_cast<unsigned>(shift)) & 0x0FU];
    }
    return text;
}

constexpr std::string_view kDockingHeader = "[Docking][Data]\n";

// The kept arrangement with more nodes at the start of its docking.
[[nodiscard]] std::string WithNodes(std::string_view nodes) {
    return Replaced(BodyOf(KeptLayout()), kDockingHeader, std::string(kDockingHeader) + std::string(nodes));
}

// Gives to a shell a body whose settings were changed, with the right sum, and checks that it is refused at
// the line with `part` for `reason`, before ImGui sees it: the shell opens in its default arrangement.
void CheckDockingRefused(const std::string& body, std::string_view part, std::string_view reason) {
    LayoutFixture fixture;
    const Result<void> taken = fixture.shell.TakeLayout(Sealed(body));
    REQUIRE_FALSE(taken.has_value());
    CHECK(taken.error().message ==
          "the line " + LineWith(body, part) + " of the arrangement " + std::string(reason));
    fixture.Frames(kSettledFrames);
    CheckDefaultArrangement(fixture);
}

// A shell with a panel on each side that was there before the center and the lower right side, in the order
// of the sides.
struct FourSidesFixture : ShellFixture {
    WindowSight left;
    WindowSight right;
    WindowSight bottom;
    WindowSight lowerLeft;

    FourSidesFixture() {
        Add(kLeftPanel, PanelSide::Left, left);
        Add(kRightPanel, PanelSide::Right, right);
        Add(kBottomPanel, PanelSide::Bottom, bottom);
        Add("Test Panel D", PanelSide::LowerLeft, lowerLeft);
    }
};

// What the shell of FourSidesFixture wrote before each tool could choose its arrangement, copied from its
// file at the commit e177583: the default arrangement, and one that a person changed, with the left side made
// 60 pixels wider, the right panel floating over the center and the bottom panel closed.
constexpr std::string_view kDefaultBefore = R"(; Nexum authoring layout, version 2
[Window][Test Panel A]
Pos=0,19
Size=204,275
Collapsed=0
DockId=0x00000007,0

[Window][Test Panel B]
Pos=512,19
Size=128,461
Collapsed=0
DockId=0x00000004,0

[Window][Test Panel C]
Pos=206,320
Size=304,160
Collapsed=0
DockId=0x00000006,0

[Window][Test Panel D]
Pos=0,296
Size=204,184
Collapsed=0
DockId=0x00000008,0

[Window][WindowOverViewport_11111111]
Pos=0,19
Size=640,461
Collapsed=0

[Window][Debug##Default]
Pos=60,60
Size=400,400
Collapsed=0

[Docking][Data]
DockSpace       ID=0xBACC74EC Window=0x1BBC0F80 Pos=0,19 Size=640,461 Split=X
  DockNode      ID=0x00000001 Parent=0xBACC74EC SizeRef=204,480 Split=Y
    DockNode    ID=0x00000007 Parent=0x00000001 SizeRef=204,286 Selected=0x286F52C4
    DockNode    ID=0x00000008 Parent=0x00000001 SizeRef=204,192 Selected=0xF03B83D8
  DockNode      ID=0x00000002 Parent=0xBACC74EC SizeRef=434,480 Split=X
    DockNode    ID=0x00000003 Parent=0x00000002 SizeRef=304,480 Split=Y
      DockNode  ID=0x00000005 Parent=0x00000003 SizeRef=304,318 CentralNode=1
      DockNode  ID=0x00000006 Parent=0x00000003 SizeRef=304,160 Selected=0x584D8D9C
    DockNode    ID=0x00000004 Parent=0x00000002 SizeRef=128,480 Selected=0x605CE230

[Nexum Panel][Test Panel A]
Open=1

[Nexum Panel][Test Panel B]
Open=1

[Nexum Panel][Test Panel C]
Open=1

[Nexum Panel][Test Panel D]
Open=1

; end of the Nexum authoring layout, sha256 d47efae91f9b15181c1c00951570d1ea518f32e568019d1fad7fae200ec719a3
)";
constexpr std::string_view kChangedBefore = R"(; Nexum authoring layout, version 2
[Window][Test Panel A]
Pos=0,19
Size=264,275
Collapsed=0
DockId=0x00000007,0

[Window][Test Panel B]
Pos=310,141
Size=128,414
Collapsed=0

[Window][Test Panel C]
Pos=266,320
Size=374,160
Collapsed=0
DockId=0x00000006,0

[Window][Test Panel D]
Pos=0,296
Size=264,184
Collapsed=0
DockId=0x00000008,0

[Window][WindowOverViewport_11111111]
Pos=0,19
Size=640,461
Collapsed=0

[Window][Debug##Default]
Pos=60,60
Size=400,400
Collapsed=0

[Docking][Data]
DockSpace     ID=0xBACC74EC Window=0x1BBC0F80 Pos=0,19 Size=640,461 Split=X
  DockNode    ID=0x00000001 Parent=0xBACC74EC SizeRef=264,480 Split=Y
    DockNode  ID=0x00000007 Parent=0x00000001 SizeRef=204,286 Selected=0x286F52C4
    DockNode  ID=0x00000008 Parent=0x00000001 SizeRef=204,192 Selected=0xF03B83D8
  DockNode    ID=0x00000002 Parent=0xBACC74EC SizeRef=374,480 Split=Y
    DockNode  ID=0x00000005 Parent=0x00000002 SizeRef=304,318 CentralNode=1
    DockNode  ID=0x00000006 Parent=0x00000002 SizeRef=304,160 Selected=0x584D8D9C

[Nexum Panel][Test Panel A]
Open=1

[Nexum Panel][Test Panel B]
Open=1

[Nexum Panel][Test Panel C]
Open=0

[Nexum Panel][Test Panel D]
Open=1

; end of the Nexum authoring layout, sha256 1ca46fcc1de90721f7dcba314455ef06684b02e0588096a98c490dfb72b9eafd
)";

// The arrangement of a tool that chooses only the name of its file.
[[nodiscard]] ToolArrangement WithFile(std::string_view name) {
    ToolArrangement arrangement;
    arrangement.fileName = name;
    return arrangement;
}

// A shell of a tool with a panel in the center and one on the lower right side, under one on the right, or
// with the sides turned around, so the default arrangement of this shell puts them elsewhere.
struct CenterFixture : ShellFixture {
    WindowSight center;
    WindowSight right;
    WindowSight lowerRight;

    explicit CenterFixture(std::string_view fileName, bool sidesTurned = false)
        : ShellFixture(WithFile(fileName)) {
        Add("Center Panel", sidesTurned ? PanelSide::Left : PanelSide::Center, center);
        Add("Right Panel", sidesTurned ? PanelSide::Center : PanelSide::Right, right);
        Add("Lower Right Panel", sidesTurned ? PanelSide::Bottom : PanelSide::LowerRight, lowerRight);
    }
};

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
    CHECK(TextOf(folder.LayoutFile()) == first.shell.LayoutText());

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
    std::filesystem::path newFile = missing / kDefaultLayoutFileName;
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

// The hour of fuzzing of M1 (CA-13 of slice 7) found the first of these texts: the sum of an arrangement says
// that its text is the one that was summed, and not that ImGui can read it.
TEST_CASE(
    "[0005-CA-08] a docking that ImGui would not write is refused with its line and the reason, even with "
    "the right sum") {
    // The kept docking: the background is split in the node 1, with the left panel, and the node 2, split in
    // the node 3 and the node 4, with the right panel; the node 3 is split in the node 5, the center, and the
    // node 6, with the bottom panel.
    const std::string body = BodyOf(KeptLayout());
    constexpr std::string_view kNotANode = "is not a node of the docking as ImGui writes it";

    SUBCASE("a broken line of a node, which ImGui leaves out, so the tree has a piece missing") {
        CheckDockingRefused(Replaced(body, " ID=0x00000001 ", " ID50x00000001 "), "ID50x00000001", kNotANode);
    }
    SUBCASE("numbers that ImGui reads in another way") {
        const auto withWidth = [&body](std::string_view width) {
            return ReplacedAfter(body, " ID=0x00000001 ",
                                 "SizeRef=", "SizeRef=" + std::string(width) + ",9 ");
        };
        CheckDockingRefused(withWidth("012"), "SizeRef=012,", kNotANode);
        CheckDockingRefused(withWidth("0x10"), "SizeRef=0x10,", kNotANode);
        CheckDockingRefused(withWidth("32768"), "SizeRef=32768,", kNotANode);
        CheckDockingRefused(Replaced(body, " ID=0x00000001 ", " ID=0x00000000 "), "0x00000000", kNotANode);
    }
    SUBCASE("a line with something after the node") {
        CheckDockingRefused(ReplacedAfter(body, " ID=0x00000001 ", "\n", " Other=1\n"), "Other=1", kNotANode);
    }
    SUBCASE("a node that is split and has one child") {
        const std::size_t at = body.find(" ID=0x00000001 ");
        REQUIRE(at != std::string::npos);
        const std::size_t start = body.rfind('\n', at) + 1;
        std::string missing = body;
        missing.erase(start, body.find('\n', at) + 1 - start);
        CheckDockingRefused(missing, " ID=0xBACC74EC ",
                            "has the node 0xBACC74EC, which is split and has 1 children, not 2");
    }
    SUBCASE("a node that is its own parent, whose tree never ends") {
        CheckDockingRefused(
            Replaced(body, " ID=0x00000001 Parent=0xBACC74EC ", " ID=0x00000001 Parent=0x00000001 "),
            " ID=0x00000001 ", "has the node 0x00000001, whose parent 0x00000001 does not come before it");
    }
    SUBCASE("a node with children that is not split") {
        CheckDockingRefused(ReplacedAfter(body, " ID=0x00000003 ", " Split=Y", ""), " ID=0x00000005 ",
                            "has the node 0x00000005, whose parent 0x00000003 is not split");
    }
    SUBCASE("a third child") {
        CheckDockingRefused(
            Replaced(body, " ID=0x00000004 Parent=0x00000002 ", " ID=0x00000004 Parent=0xBACC74EC "),
            " ID=0x00000004 ", "has the node 0x00000004, the third child of 0xBACC74EC");
    }
    SUBCASE("a node that comes twice") {
        CheckDockingRefused(Replaced(body, " ID=0x00000006 ", " ID=0x00000001 "),
                            " ID=0x00000001 Parent=0x00000003 ", "has the node 0x00000001 again");
    }
    SUBCASE("a space of docking inside a tree") {
        CheckDockingRefused(Replaced(body, "DockNode  ID=0x00000005 ", "DockSpace ID=0x00000005 "),
                            " ID=0x00000005 ", "has the node 0x00000005, a space of docking with a parent");
    }
    SUBCASE("the background of the shell inside another tree, and not as a space of docking") {
        constexpr std::string_view kReason =
            "has the background of the shell, 0xBACC74EC, as a node that is not a space of docking";
        CheckDockingRefused(Replaced(body, "DockSpace ", "DockNode  "), " ID=0xBACC74EC ", kReason);
        const std::string inside = WithNodes("DockNode ID=0x00000007 Pos=60,60 Size=300,200 Split=X\n"
                                             "DockNode ID=0xBACC74EC Parent=0x00000007 SizeRef=149,200\n");
        CheckDockingRefused(inside, " ID=0xBACC74EC Parent=0x00000007 ", kReason);
    }
    SUBCASE("sizes that no node has") {
        CheckDockingRefused(ReplacedAfter(body, " ID=0x00000001 ", "SizeRef=", "SizeRef=-"),
                            " ID=0x00000001 ", "has the node 0x00000001 with a negative size");
        CheckDockingRefused(WithNodes("DockNode ID=0x00000007 Pos=60,60 Size=300,0\n"), " ID=0x00000007 ",
                            "has the node 0x00000007 without a parent and with a size that is not positive");
        CheckDockingRefused(WithNodes("DockNode ID=0x00000007 Pos=60,60 Size=300,200 Split=X\n"
                                      "DockNode ID=0x00000008 Parent=0x00000007 SizeRef=0,200\n"
                                      "DockNode ID=0x00000009 Parent=0x00000007 SizeRef=0,200\n"),
                            " ID=0x00000007 ",
                            "has the node 0x00000007, whose children have no size along its split");
    }
    SUBCASE("centers that ImGui does not make") {
        CheckDockingRefused(ReplacedAfter(body, " ID=0x00000006 ", " Selected=", " CentralNode=1 Selected="),
                            " ID=0x00000006 ", "has the node 0x00000006, the second center of its tree");
        CheckDockingRefused(ReplacedAfter(body, " ID=0x00000003 ", " Split=Y", " Split=Y CentralNode=1"),
                            " ID=0x00000003 ", "has the node 0x00000003, which is a center and is split");
        CheckDockingRefused(WithNodes("DockNode ID=0x00000007 Pos=60,60 Size=300,200 CentralNode=1\n"),
                            " ID=0x00000007 ",
                            "has the node 0x00000007, a center outside a space of docking");
    }
}

// The same hour of fuzzing: what ImGui could take as a part of the docking outside its lines.
TEST_CASE(
    "[0005-CA-08] a text that hides a docking from the check of the shell is refused with its line and the "
    "reason, even with the right sum") {
    const std::string body = BodyOf(KeptLayout());

    SUBCASE("a section that ImGui reads as the docking, because it leaves out what comes before ###") {
        CheckDockingRefused(Replaced(body, kDockingHeader, "[Other###Docking][Data]\n"), "[Other###Docking]",
                            "opens a section that the shell does not write");
    }
    SUBCASE("a line that ImGui ends at a carriage return alone") {
        CheckDockingRefused(Replaced(body, kDockingHeader, "; a comment\r" + std::string(kDockingHeader)),
                            "; a comment", "has a control character");
    }
    SUBCASE("a docked window that no one sees, by its name and by a name that ImGui takes as the same") {
        constexpr std::string_view kReason = "docks the window Debug##Default, which no one sees";
        const std::string header = "[Window][Debug##Default]\n";
        const std::string docked = "DockId=0x00000001,7\n";
        CheckDockingRefused(Replaced(body, header, header + docked), docked, kReason);
        CheckDockingRefused(Replaced(body, header, "[Window][Other###Debug##Default]\n" + docked), docked,
                            kReason);
    }
}

TEST_CASE(
    "[0005-CA-08] a floating window split in two panels and every option of a node that ImGui writes are "
    "taken, and the panels open where they were") {
    std::string body = WithNodes(
        "DockNode    ID=0x00000007 Pos=60,80 Size=301,200 Split=X NoResize=1\n"
        "  DockNode  ID=0x00000008 Parent=0x00000007 SizeRef=149,200 NoTabBar=1 NoWindowMenuButton=1\n"
        "  DockNode  ID=0x00000009 Parent=0x00000007 SizeRef=150,200 HiddenTabBar=1 NoCloseButton=1 "
        "Selected=0x605CE230\n");
    body = ReplacedAfter(body, "[Window][Test Panel A]\n", "DockId=0x00000001", "DockId=0x00000008");
    body = ReplacedAfter(body, "[Window][Test Panel B]\n", "DockId=0x00000004", "DockId=0x00000009");
    LayoutFixture fixture;
    const Result<void> taken = fixture.shell.TakeLayout(Sealed(body));
    REQUIRE_MESSAGE(taken.has_value(), (taken ? "" : taken.error().message));
    fixture.Frames(kSettledFrames);
    CHECK(fixture.sights.left.docked);
    CHECK(fixture.sights.right.docked);
    CHECK(Near(fixture.sights.left.corner.x, 60.0F));
    CHECK(Near(fixture.sights.left.corner.y, 80.0F));
    CHECK(Near(fixture.sights.right.corner.x + fixture.sights.right.size.x, 361.0F));
    CHECK(Near(fixture.sights.right.corner.y, 80.0F));
    // What this shell writes is taken by the next one, with the floating window in its place.
    LayoutFixture next;
    const Result<void> again = next.shell.TakeLayout(fixture.shell.LayoutText());
    REQUIRE_MESSAGE(again.has_value(), (again ? "" : again.error().message));
    next.Frames(kSettledFrames);
    CHECK(SamePlace(next.sights.left, fixture.sights.left));
    CHECK(SamePlace(next.sights.right, fixture.sights.right));
}

TEST_CASE(
    "[0005-CA-08] a docking with 64 nodes from its top to its deepest is taken, and one more is refused with "
    "the reason") {
    constexpr std::uint32_t kFirstId = 0x100;
    // A floating window whose tree goes down one node at a time: each level splits the second node of the one
    // above it, and the left panel is in the deepest node.
    const auto deep = [](std::uint32_t depth) {
        std::string nodes = "DockNode ID=" + NodeId(kFirstId) + " Pos=60,80 Size=300,200";
        std::uint32_t last = kFirstId;
        for (std::uint32_t level = 2; level <= depth; ++level) {
            const std::string child = " Parent=" + NodeId(last) + " SizeRef=100,100";
            nodes += " Split=X\nDockNode ID=" + NodeId(last + 1) + child;
            nodes += "\nDockNode ID=" + NodeId(last + 2) + child;
            last += 2;
        }
        return ReplacedAfter(WithNodes(nodes + "\n"), "[Window][Test Panel A]\n", "DockId=0x00000001",
                             "DockId=" + NodeId(last));
    };
    LayoutFixture fixture;
    const Result<void> taken = fixture.shell.TakeLayout(Sealed(deep(64)));
    REQUIRE_MESSAGE(taken.has_value(), (taken ? "" : taken.error().message));
    fixture.Frames(kSettledFrames);
    CHECK(fixture.sights.left.docked);
    CHECK(Near(fixture.sights.left.corner.x, 60.0F));

    // The first node of the level 65, which comes after two nodes of each level from 2 to 64.
    const std::string tooDeep = NodeId(kFirstId + (2 * 63) + 1);
    CheckDockingRefused(deep(65), " ID=" + tooDeep + " ",
                        "has the node " + tooDeep + " deeper than the limit of 64");
}

TEST_CASE("[0008-CA-11] a tool that chooses nothing has the default arrangement of before, byte by byte") {
    FourSidesFixture fixture;
    fixture.Frames(kSettledFrames);
    CHECK(fixture.shell.LayoutText() == kDefaultBefore);
}

TEST_CASE(
    "[0008-CA-11] a file that the shell wrote before each tool had its own is read, puts each window where "
    "it was, and is written again byte by byte") {
    const TestFolder folder("before");
    WriteText(folder.Path() / "authoring-layout.ini", kChangedBefore);
    FourSidesFixture fixture;
    fixture.shell.ReadLayout(folder.Path());
    CHECK(fixture.LastEntry().level == LogLevel::Info);
    CHECK(fixture.LastEntry().message == "the tools open in the arrangement of authoring-layout.ini");
    CHECK_FALSE(fixture.shell.IsPanelOpen(kBottomPanel));
    fixture.Frames(kSettledFrames);

    // The places are those of the file, and not those of the default arrangement.
    CHECK(fixture.left.docked);
    CHECK(Near(fixture.left.size.x, 264.0F));
    CHECK(fixture.lowerLeft.docked);
    CHECK(Near(fixture.lowerLeft.corner.y, 296.0F));
    CHECK_FALSE(fixture.right.docked);
    CHECK(Near(fixture.right.corner.x, 310.0F));
    CHECK(Near(fixture.right.corner.y, 141.0F));
    CHECK(fixture.bottom.draws == 0);

    fixture.shell.WriteLayout(folder.Path());
    CHECK(TextOf(folder.Path() / "authoring-layout.ini") == kChangedBefore);
}

TEST_CASE(
    "[0008-CA-11] an arrangement with a panel in the center and one on the lower right side is written, "
    "checked and read again") {
    const TestFolder folder("center");
    CenterFixture first("first-layout.ini");
    first.Frames(kSettledFrames);
    REQUIRE(first.center.docked);
    REQUIRE(first.right.docked);
    REQUIRE(first.lowerRight.docked);
    REQUIRE(first.lowerRight.corner.y > first.right.corner.y + first.right.size.y);
    first.shell.WriteLayout(folder.Path());
    const std::string text = TextOf(folder.Path() / "first-layout.ini");
    INFO("the arrangement:\n", text);
    // The center is a node with a window, which the docking of before never had.
    CHECK(text.find(" CentralNode=1 Selected=0x") != std::string::npos);

    // The second shell declares other sides, so only the file puts its panels where the first had them.
    CenterFixture second("first-layout.ini", true);
    second.shell.ReadLayout(folder.Path());
    CHECK(second.LastEntry().level == LogLevel::Info);
    CHECK(second.LastEntry().message == "the tools open in the arrangement of first-layout.ini");
    second.Frames(kSettledFrames);
    CHECK(second.center.docked);
    CHECK(second.right.docked);
    CHECK(second.lowerRight.docked);
    CHECK(SamePlace(second.center, first.center));
    CHECK(SamePlace(second.right, first.right));
    CHECK(SamePlace(second.lowerRight, first.lowerRight));
    const auto area = second.shell.SceneArea();
    REQUIRE(area.has_value());
    CHECK(area->width == 0);
    second.shell.WriteLayout(folder.Path());
    CHECK(TextOf(folder.Path() / "first-layout.ini") == text);

    // The center alone, with no other node in the docking, and a docking that lost a node beside a taken
    // center, which is still refused.
    ShellFixture alone;
    WindowSight sight;
    alone.Add("Center Panel", PanelSide::Center, sight);
    alone.Frames(kSettledFrames);
    ShellFixture next;
    WindowSight nextSight;
    next.Add("Center Panel", PanelSide::Left, nextSight);
    const Result<void> taken = next.shell.TakeLayout(alone.shell.LayoutText());
    REQUIRE_MESSAGE(taken.has_value(), (taken ? "" : taken.error().message));
    next.Frames(kSettledFrames);
    CHECK(nextSight.docked);
    CHECK(SamePlace(nextSight, sight));

    std::string missing = BodyOf(text);
    const std::size_t at = missing.rfind('\n', missing.find(" CentralNode=1 Selected=0x")) + 1;
    missing.erase(at, missing.find('\n', at) + 1 - at);
    ShellFixture refusing;
    const Result<void> refused = refusing.shell.TakeLayout(Sealed(missing));
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().message.ends_with(", which is split and has 1 children, not 2"));
}

TEST_CASE(
    "[0008-CA-11] each tool keeps its arrangement in a file of its own, and never changes the one of the "
    "other in the same folder") {
    const TestFolder folder("two_tools");
    const std::filesystem::path defaultFile = folder.Path() / "authoring-layout.ini";
    const std::filesystem::path otherFile = folder.Path() / "other-layout.ini";
    LayoutFixture first;
    first.Frames(kSettledFrames);
    first.shell.WriteLayout(folder.Path());
    const std::string firstText = TextOf(defaultFile);

    // The other tool opens, with nothing kept yet, although the file of the first is there; it is changed and
    // closed.
    CenterFixture other("other-layout.ini");
    other.shell.ReadLayout(folder.Path());
    CHECK(other.sink.Entries().size() == 1);
    other.Frames(kSettledFrames);
    CHECK(other.center.docked);
    CHECK_FALSE(std::filesystem::exists(otherFile));
    other.shell.WriteLayout(folder.Path());
    CHECK(other.LastEntry().level == LogLevel::Info);
    CHECK(other.LastEntry().message == "the arrangement of the tools was kept in other-layout.ini");
    const std::string otherText = TextOf(otherFile);
    CHECK(otherText == other.shell.LayoutText());
    CHECK(otherText != firstText);
    CHECK(TextOf(defaultFile) == firstText);

    // The first tool opens again with its own, is changed and closed, and the file of the other stays.
    LayoutFixture again(true);
    again.shell.ReadLayout(folder.Path());
    CHECK(again.LastEntry().message == "the tools open in the arrangement of authoring-layout.ini");
    again.Frames(kSettledFrames);
    CHECK(SamePlace(again.sights.left, first.sights.left));
    LayoutFixture changed(true);
    changed.Frames(kSettledFrames);
    changed.shell.WriteLayout(folder.Path());
    CHECK(TextOf(defaultFile) != firstText);
    CHECK(TextOf(otherFile) == otherText);

    // Only the two files are in the folder.
    const auto files = std::filesystem::directory_iterator(folder.Path());
    CHECK(std::distance(begin(files), end(files)) == 2);
}

TEST_CASE(
    "[0008-CA-11] a tool that stops while it writes, and a writing that fails, leave the file of any name "
    "as it was, and the log says only the name") {
    for (const std::string_view name : {kDefaultLayoutFileName, std::string_view{"other-layout.ini"}}) {
        CAPTURE(name);
        const TestFolder folder("stopped");
        const std::filesystem::path file = folder.Path() / name;
        std::filesystem::path newFile = file;
        newFile += ".new";
        CenterFixture first(name);
        first.Frames(kSettledFrames);
        first.shell.WriteLayout(folder.Path());
        const std::string kept = TextOf(file);

        // A program that stopped in the middle of its writing left a part of the new file next to the kept
        // one, which is still read, whole; the next writing takes the part away.
        WriteText(newFile, std::string_view(kept).substr(0, kept.size() / 2));
        CenterFixture second(name, true);
        second.shell.ReadLayout(folder.Path());
        CHECK(second.LastEntry().message == "the tools open in the arrangement of " + std::string(name));
        second.Frames(kSettledFrames);
        CHECK(SamePlace(second.center, first.center));
        second.shell.WriteLayout(folder.Path());
        CHECK_FALSE(std::filesystem::exists(newFile));
        CHECK(TextOf(file) == kept);

        // A folder in the place of the new file makes the writing fail.
        std::filesystem::create_directory(newFile);
        CenterFixture third(name, true);
        third.Frames(kSettledFrames);
        REQUIRE(third.shell.LayoutText() != kept);
        third.shell.WriteLayout(folder.Path());
        const MemoryLogSink::Entry& warning = third.LastEntry();
        CHECK(warning.level == LogLevel::Warning);
        CHECK(warning.message.starts_with(
            "the arrangement of the tools was not kept: could not write the file " + std::string(name) +
            ".new"));
        CHECK(warning.message.find(Utf8(folder.Path())) == std::string::npos);
        CHECK(TextOf(file) == kept);

        // A kept file that was cut is left out, and the log says it by its name too.
        WriteText(file, std::string_view(kept).substr(0, kept.size() / 2));
        CenterFixture fourth(name);
        fourth.shell.ReadLayout(folder.Path());
        CHECK(fourth.LastEntry().level == LogLevel::Warning);
        CHECK(fourth.LastEntry().message.starts_with(
            "the tools open in the default arrangement: " + std::string(name) + " was left out, because "));
        CHECK(fourth.LastEntry().message.find(Utf8(folder.Path())) == std::string::npos);
    }
}
