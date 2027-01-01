// The panels of the shell of slice 5 (CA-07): neutral panels of the tests, with nothing of a game, added to
// the shell, closed and opened by fake clicks on the lines of the Tools menu, and docked by the default
// arrangement on the side each one declares, since slice 6 also the lower left side (CA-13 of slice 6); and
// the area of the scene that they leave free (CA-15, the decision of the owner in T24). Since slice 8, also
// the shares that each tool chooses, the center and the lower right side (CA-11 of slice 8). The tests give
// the shell the events that the platform would send, and the panels read their windows with ImGui, through
// the single header of the module (ADR 0049).
#include <doctest/doctest.h>

#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <string_view>

#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Authoring/Panel.hpp"
#include "Nexum/Authoring/ToolArrangement.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Platform/Input.hpp"
#include "Nexum/Render/OverlayList.hpp"
#include "ShellFixture.hpp"

using nexum::authoring::EventUse;
using nexum::authoring::PanelEntry;
using nexum::authoring::PanelSide;
using nexum::authoring::SideShares;
using nexum::authoring::ToolArrangement;
using nexum::authoring::ToolShell;
using nexum::authoring_tests::kFrameTime;
using nexum::authoring_tests::kTarget;
using nexum::authoring_tests::kTargetHeight;
using nexum::authoring_tests::kTargetWidth;
using nexum::authoring_tests::Near;
using nexum::authoring_tests::ShellFixture;
using nexum::authoring_tests::WindowSight;
using nexum::core::Result;
using nexum::core::Vec2;
using nexum::platform::Event;
using nexum::platform::EventKind;
using nexum::platform::MouseButton;

namespace {

void CheckRefused(const Result<void>& added, std::string_view reason) {
    REQUIRE_FALSE(added.has_value());
    CHECK(added.error().message == reason);
}

// Where the fake clicks go, from the style of ImGui and the size of its letters. The bar of the menu is as
// high as a frame of ImGui (the letters and the padding of a frame above and below them), and the word of the
// menu starts after the spacing between items. The menu opens under the bar, with the padding of a window,
// and its lines are as high as the letters, with the spacing between items: a click in the middle of a line
// can only choose that line.
struct MenuPlaces {
    float barHeight = 0.0F;
    Vec2 menu{0.0F, 0.0F};
    float firstLineMiddle = 0.0F;
    float lineStep = 0.0F;

    [[nodiscard]] Vec2 Line(int index) const {
        return Vec2{menu.x, firstLineMiddle + (static_cast<float>(index) * lineStep)};
    }
};

// One frame of the shell that measures where the clicks go.
[[nodiscard]] MenuPlaces MeasureMenu(ShellFixture& fixture) {
    ++fixture.frame;
    fixture.shell.BeginFrame(kTarget, kFrameTime);
    const ImGuiStyle& style = ImGui::GetStyle();
    const float letters = ImGui::GetFontSize();
    MenuPlaces places;
    places.barHeight = ImGui::GetFrameHeight();
    places.menu =
        Vec2{style.ItemSpacing.x + (ImGui::CalcTextSize("Ferramentas").x / 2.0F), places.barHeight / 2.0F};
    places.firstLineMiddle = places.barHeight + style.WindowPadding.y + (letters / 2.0F);
    places.lineStep = letters + style.ItemSpacing.y;
    fixture.shell.DrawTools();
    fixture.shell.EndFrame();
    return places;
}

[[nodiscard]] Event PointerAt(Vec2 place) {
    Event event;
    event.kind = EventKind::PointerMoved;
    event.pointer = place;
    return event;
}

[[nodiscard]] Event ButtonEvent(EventKind kind, Vec2 place) {
    Event event;
    event.kind = kind;
    event.button = MouseButton::Left;
    event.pointer = place;
    return event;
}

// A click of the left button at `place`, as the platform would send it, and who used the button that went
// down. ImGui takes a move of the pointer and each change of a button at the start of a frame of its own.
[[nodiscard]] EventUse Click(ShellFixture& fixture, Vec2 place) {
    static_cast<void>(fixture.shell.OnEvent(PointerAt(place)));
    fixture.Frame();
    const EventUse pressed = fixture.shell.OnEvent(ButtonEvent(EventKind::MouseButtonPressed, place));
    fixture.Frame();
    static_cast<void>(fixture.shell.OnEvent(ButtonEvent(EventKind::MouseButtonReleased, place)));
    fixture.Frame();
    return pressed;
}

[[nodiscard]] bool MenuOpen() {
    return ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);
}

// Opens the Tools menu with a click on its word and chooses the line `index`, counted from 0, with a click in
// its middle. The menu closes when a line is chosen.
void ChooseLine(ShellFixture& fixture, const MenuPlaces& places, int index) {
    REQUIRE_FALSE(MenuOpen());
    CHECK(Click(fixture, places.menu) == EventUse::Shell);
    REQUIRE(MenuOpen());
    CHECK(Click(fixture, places.Line(index)) == EventUse::Shell);
    CHECK_FALSE(MenuOpen());
}

// Presses the left button at `from` and moves the pointer to `to` in small steps, as a hand does, with the
// button still down.
void HoldAndMove(ShellFixture& fixture, Vec2 from, Vec2 to) {
    constexpr int kSteps = 10;
    static_cast<void>(fixture.shell.OnEvent(PointerAt(from)));
    fixture.Frames(2);
    static_cast<void>(fixture.shell.OnEvent(ButtonEvent(EventKind::MouseButtonPressed, from)));
    fixture.Frames(2);
    for (int step = 1; step <= kSteps; ++step) {
        const float part = static_cast<float>(step) / static_cast<float>(kSteps);
        static_cast<void>(fixture.shell.OnEvent(PointerAt(from + ((to - from) * part))));
        fixture.Frame();
    }
    fixture.Frames(2);
}

void Release(ShellFixture& fixture, Vec2 place) {
    static_cast<void>(fixture.shell.OnEvent(ButtonEvent(EventKind::MouseButtonReleased, place)));
    fixture.Frames(3);
}

// A place over the title of a window, which moves it, past the button at the left end of the title.
[[nodiscard]] Vec2 TitleOf(const WindowSight& sight) {
    return Vec2{sight.corner.x + 40.0F, sight.corner.y + (ImGui::GetFrameHeight() / 2.0F)};
}

[[nodiscard]] Vec2 MiddleOf(const WindowSight& sight) {
    return Vec2{sight.corner.x + (sight.size.x / 2.0F), sight.corner.y + (sight.size.y / 2.0F)};
}

// Whether `size` is the share of `whole`, but for the pixels that the lines between the sides take, 2 for
// each cut, and the rounding of each one.
[[nodiscard]] bool IsShare(float size, float share, float whole) {
    return std::abs(size - (share * whole)) <= 3.0F;
}

[[nodiscard]] nexum::render::ClipRect SceneAreaOf(const ShellFixture& fixture) {
    const auto area = fixture.shell.SceneArea();
    REQUIRE(area.has_value());
    return *area;
}

[[nodiscard]] bool IsEmpty(const nexum::render::ClipRect& area) {
    return area.width == 0 && area.height == 0;
}

// The arrangement of a tool that chooses only its shares.
[[nodiscard]] ToolArrangement WithShares(const SideShares& shares) {
    ToolArrangement arrangement;
    arrangement.shares = shares;
    return arrangement;
}

} // namespace

TEST_CASE(
    "[0005-CA-10] while the Tools menu is open, a key that goes down is the shell's, and Esc closes it") {
    ShellFixture fixture;
    WindowSight sight;
    fixture.Add("Test Panel A", PanelSide::Left, sight);
    const MenuPlaces places = MeasureMenu(fixture);
    fixture.Frames(2);
    const auto key = [&fixture](EventKind kind) {
        Event event;
        event.kind = kind;
        event.key = nexum::platform::Key::Escape;
        return fixture.shell.OnEvent(event);
    };

    CHECK(Click(fixture, places.menu) == EventUse::Shell);
    REQUIRE(MenuOpen());
    // A few frames later, with no control of ImGui active, the menu is still open, and Esc goes only to the
    // shell, which closes the menu with it. The program, which closes the window with Esc, never sees it.
    fixture.Frames(3);
    REQUIRE(MenuOpen());
    CHECK(key(EventKind::KeyPressed) == EventUse::Shell);
    fixture.Frame();
    CHECK(key(EventKind::KeyReleased) == EventUse::Program);
    fixture.Frame();
    CHECK_FALSE(MenuOpen());
    CHECK(fixture.shell.IsPanelOpen("Test Panel A"));

    // With the menu closed, Esc is the program's again.
    fixture.Frames(2);
    CHECK(key(EventKind::KeyPressed) == EventUse::Program);
}

TEST_CASE("[0005-CA-07] the shell adds neutral panels, open, and draws each one in its window") {
    ShellFixture fixture;
    WindowSight first;
    WindowSight second;
    fixture.Add("Test Panel A", PanelSide::Left, first);
    fixture.Add("Test Panel B", PanelSide::Right, second);
    CHECK(fixture.shell.IsPanelOpen("Test Panel A"));
    CHECK(fixture.shell.IsPanelOpen("Test Panel B"));
    CHECK_FALSE(fixture.shell.IsPanelOpen("Test Panel C"));
    CHECK(first.draws == 0);

    fixture.Frames(2);
    CHECK(first.draws == 2);
    CHECK(second.draws == 2);
    CHECK(fixture.DrewLast(first));
    CHECK(fixture.DrewLast(second));
}

TEST_CASE("[0005-CA-07] the Tools menu closes and opens each panel with fake clicks on its lines") {
    ShellFixture fixture;
    WindowSight first;
    WindowSight second;
    WindowSight third;
    fixture.Add("Test Panel A", PanelSide::Left, first);
    fixture.Add("Test Panel B", PanelSide::Right, second);
    fixture.Add("Test Panel C", PanelSide::Bottom, third);
    const MenuPlaces places = MeasureMenu(fixture);
    fixture.Frames(2);

    // The lines keep the order in which the panels were added: the second line is the second panel.
    ChooseLine(fixture, places, 1);
    CHECK(fixture.shell.IsPanelOpen("Test Panel A"));
    CHECK_FALSE(fixture.shell.IsPanelOpen("Test Panel B"));
    CHECK(fixture.shell.IsPanelOpen("Test Panel C"));
    const int closedDraws = second.draws;
    fixture.Frames(2);
    CHECK(second.draws == closedDraws);
    CHECK(fixture.DrewLast(first));
    CHECK(fixture.DrewLast(third));

    // Opened again, the panel is drawn again, on the side of the default arrangement.
    ChooseLine(fixture, places, 1);
    CHECK(fixture.shell.IsPanelOpen("Test Panel B"));
    fixture.Frame();
    CHECK(fixture.DrewLast(second));
    CHECK(second.docked);
    CHECK(Near(second.corner.x + second.size.x, kTargetWidth));

    ChooseLine(fixture, places, 0);
    ChooseLine(fixture, places, 2);
    CHECK_FALSE(fixture.shell.IsPanelOpen("Test Panel A"));
    CHECK(fixture.shell.IsPanelOpen("Test Panel B"));
    CHECK_FALSE(fixture.shell.IsPanelOpen("Test Panel C"));
    fixture.Frame();
    CHECK_FALSE(fixture.DrewLast(first));
    CHECK(fixture.DrewLast(second));
    CHECK_FALSE(fixture.DrewLast(third));
}

TEST_CASE(
    "[0005-CA-07] an empty or repeated name is refused with the reason, and the shell keeps its panels") {
    ShellFixture fixture;
    WindowSight kept;
    WindowSight refused;
    fixture.Add("Test Panel", PanelSide::Left, kept);

    CheckRefused(fixture.TryAdd(PanelEntry{.name = "", .title = "Empty", .side = PanelSide::Left}, refused),
                 "the name of a panel is empty");
    CheckRefused(
        fixture.TryAdd(PanelEntry{.name = "Test Panel", .title = "Again", .side = PanelSide::Right}, refused),
        "the shell already has a panel named \"Test Panel\"");
    // The name identifies the panel in a file, so it keeps to ASCII letters, digits and spaces.
    for (const std::string_view name :
         {std::string_view{" Test Panel"}, std::string_view{"Test Panel "}, std::string_view{"Test/Panel"},
          std::string_view{"Test#Panel"}, std::string_view{"Test\xC3\xA9"}}) {
        INFO("the name: ", std::string(name));
        CheckRefused(
            fixture.TryAdd(PanelEntry{.name = name, .title = "Other", .side = PanelSide::Left}, refused),
            "the name of the panel \"" + std::string(name) +
                "\" must be ASCII letters, digits and spaces, without a space at either end");
    }
    CheckRefused(
        fixture.TryAdd(PanelEntry{.name = "Other Panel", .title = "", .side = PanelSide::Left}, refused),
        "the panel \"Other Panel\" has no text for the Tools menu");
    CheckRefused(
        fixture.TryAdd(PanelEntry{.name = "Other Panel", .title = "Other##Hidden", .side = PanelSide::Left},
                       refused),
        "the text of the panel \"Other Panel\" has \"##\", which ImGui does not show");

    // Only the panel that was taken is open and drawn.
    CHECK(fixture.shell.IsPanelOpen("Test Panel"));
    CHECK_FALSE(fixture.shell.IsPanelOpen("Other Panel"));
    fixture.Frames(2);
    CHECK(kept.draws == 2);
    CHECK(refused.draws == 0);
}

TEST_CASE("[0005-CA-07] the shell holds 32 panels and refuses one more with the reason") {
    ShellFixture fixture;
    WindowSight sight;
    static_assert(ToolShell::kMaxPanels == 32);
    for (int number = 1; number <= 32; ++number) {
        const std::string name = "Panel " + std::to_string(number);
        fixture.Add(name, PanelSide::Bottom, sight);
    }
    CheckRefused(
        fixture.TryAdd(PanelEntry{.name = "Panel 33", .title = "Panel 33", .side = PanelSide::Bottom}, sight),
        "the shell holds at most 32 panels, so \"Panel 33\" does not fit");

    CHECK(fixture.shell.IsPanelOpen("Panel 1"));
    CHECK(fixture.shell.IsPanelOpen("Panel 32"));
    CHECK_FALSE(fixture.shell.IsPanelOpen("Panel 33"));
    // The 32 share the bottom as tabs. ImGui draws every window in the frame that docks them, and only the
    // chosen tab from then on.
    fixture.Frames(2);
    const int drawsBefore = sight.draws;
    fixture.Frame();
    CHECK(sight.draws == drawsBefore + 1);
    CHECK(sight.docked);
}

TEST_CASE("[0005-CA-07] a panel added after the first frame is refused with the reason") {
    ShellFixture fixture;
    WindowSight first;
    WindowSight late;
    fixture.Add("Test Panel A", PanelSide::Left, first);
    fixture.Frame();

    CheckRefused(
        fixture.TryAdd(PanelEntry{.name = "Test Panel B", .title = "Test Panel B", .side = PanelSide::Right},
                       late),
        "the panel \"Test Panel B\" comes after the first frame of the shell, which arranged the panels it "
        "had");
    fixture.Frame();
    CHECK_FALSE(fixture.shell.IsPanelOpen("Test Panel B"));
    CHECK(late.draws == 0);
}

TEST_CASE(
    "[0005-CA-07] the default arrangement docks each panel on the side it declares, and leaves the center "
    "to the scene") {
    ShellFixture fixture;
    WindowSight leftOne;
    WindowSight right;
    WindowSight leftTwo;
    WindowSight bottom;
    // Added out of the order of the sides: the side, not the order, decides where each one goes.
    fixture.Add("Left One", PanelSide::Left, leftOne);
    fixture.Add("Right Panel", PanelSide::Right, right);
    fixture.Add("Left Two", PanelSide::Left, leftTwo);
    fixture.Add("Bottom Panel", PanelSide::Bottom, bottom);
    const MenuPlaces places = MeasureMenu(fixture);
    // The background takes the place under the menu from the second frame on.
    fixture.Frames(2);

    // The two panels of the left are tabs of the same place: only the chosen one is drawn.
    CHECK(fixture.DrewLast(leftOne) != fixture.DrewLast(leftTwo));
    const WindowSight& left = fixture.DrewLast(leftOne) ? leftOne : leftTwo;
    REQUIRE(fixture.DrewLast(left));
    REQUIRE(fixture.DrewLast(right));
    REQUIRE(fixture.DrewLast(bottom));
    CHECK(left.docked);
    CHECK(right.docked);
    CHECK(bottom.docked);

    // The left and the right sides go from the menu to the bottom of the target, at its edges.
    CHECK(Near(left.corner.x, 0.0F));
    CHECK(Near(left.corner.y, places.barHeight));
    CHECK(Near(left.corner.y + left.size.y, kTargetHeight));
    CHECK(left.size.x < kTargetWidth / 3.0F);
    CHECK(Near(right.corner.x + right.size.x, kTargetWidth));
    CHECK(Near(right.corner.y, places.barHeight));
    CHECK(Near(right.corner.y + right.size.y, kTargetHeight));
    CHECK(right.corner.x > kTargetWidth * 2.0F / 3.0F);
    // The bottom is under the center, between the two sides.
    const float leftEdge = left.corner.x + left.size.x;
    CHECK(bottom.corner.x >= leftEdge);
    CHECK(bottom.corner.x + bottom.size.x <= right.corner.x);
    CHECK(Near(bottom.corner.y + bottom.size.y, kTargetHeight));
    CHECK(bottom.corner.y > (places.barHeight + kTargetHeight) / 2.0F);

    // The center shows the scene: a click there reaches the program, and a click on a panel stays with the
    // shell.
    const Vec2 center{(leftEdge + right.corner.x) / 2.0F, (places.barHeight + bottom.corner.y) / 2.0F};
    CHECK(Click(fixture, center) == EventUse::Program);
    const Vec2 overBottom{bottom.corner.x + (bottom.size.x / 2.0F), bottom.corner.y + (bottom.size.y / 2.0F)};
    CHECK(Click(fixture, overBottom) == EventUse::Shell);
}

// The lower left side of slice 6 (T27), used by the arrangement of the scene of the shell (CA-13).
TEST_CASE("the panels of the lower left side go under those of the left side, as wide as them, "
          "and take the whole left side when it has no other panels") {
    {
        ShellFixture fixture;
        WindowSight upper;
        WindowSight lower;
        WindowSight right;
        // Added before the panel of the left side: the side, not the order, decides where each one goes.
        fixture.Add("Lower Panel", PanelSide::LowerLeft, lower);
        fixture.Add("Left Panel", PanelSide::Left, upper);
        fixture.Add("Right Panel", PanelSide::Right, right);
        const MenuPlaces places = MeasureMenu(fixture);
        fixture.Frames(2);
        REQUIRE(fixture.DrewLast(upper));
        REQUIRE(fixture.DrewLast(lower));
        REQUIRE(fixture.DrewLast(right));
        CHECK(upper.docked);
        CHECK(lower.docked);

        // Both at the left edge and as wide as each other; the left panel from the menu down, and the lower
        // one, the smaller part, under it, past the line that separates them, down to the bottom of the
        // target.
        const float line = ImGui::GetStyle().DockingSeparatorSize;
        CHECK(Near(upper.corner.x, 0.0F));
        CHECK(Near(lower.corner.x, 0.0F));
        CHECK(Near(lower.size.x, upper.size.x));
        CHECK(Near(upper.corner.y, places.barHeight));
        CHECK(Near(lower.corner.y, upper.corner.y + upper.size.y + line));
        CHECK(Near(lower.corner.y + lower.size.y, kTargetHeight));
        CHECK(lower.size.y < upper.size.y);
        CHECK(lower.size.y > (kTargetHeight - places.barHeight) / 4.0F);
        CHECK(upper.size.x < kTargetWidth / 3.0F);
        CHECK(Near(right.corner.x + right.size.x, kTargetWidth));

        // The scene area starts past the left side, whose two parts are as wide as each other.
        const auto area = fixture.shell.SceneArea();
        REQUIRE(area.has_value());
        CHECK(Near(static_cast<float>(area->x), upper.size.x + line));
    }

    // Alone, the panel of the lower left side takes the whole left side, from the menu to the bottom.
    ShellFixture fixture;
    WindowSight lower;
    WindowSight right;
    fixture.Add("Lower Panel", PanelSide::LowerLeft, lower);
    fixture.Add("Right Panel", PanelSide::Right, right);
    const MenuPlaces places = MeasureMenu(fixture);
    fixture.Frames(2);
    REQUIRE(fixture.DrewLast(lower));
    CHECK(lower.docked);
    CHECK(Near(lower.corner.x, 0.0F));
    CHECK(Near(lower.corner.y, places.barHeight));
    CHECK(Near(lower.corner.y + lower.size.y, kTargetHeight));
    CHECK(lower.size.x < kTargetWidth / 3.0F);
}

TEST_CASE("[0005-CA-15] the scene area is the center that no panel covers, and grows when a panel closes") {
    ShellFixture fixture;
    WindowSight left;
    WindowSight right;
    WindowSight bottom;
    fixture.Add("Test Panel A", PanelSide::Left, left);
    fixture.Add("Test Panel B", PanelSide::Right, right);
    fixture.Add("Test Panel C", PanelSide::Bottom, bottom);
    CHECK_FALSE(fixture.shell.SceneArea().has_value());
    const MenuPlaces places = MeasureMenu(fixture);
    fixture.Frames(2);
    REQUIRE(fixture.DrewLast(left));
    REQUIRE(fixture.DrewLast(right));
    REQUIRE(fixture.DrewLast(bottom));

    // Under the menu, between the panels of the sides, and above the panel at the bottom, past the line that
    // separates two places of the background, where the pointer resizes them.
    const auto area = fixture.shell.SceneArea();
    REQUIRE(area.has_value());
    const auto edge = [](std::int32_t pixels) { return static_cast<float>(pixels); };
    const float line = ImGui::GetStyle().DockingSeparatorSize;
    CAPTURE(area->x);
    CAPTURE(area->y);
    CAPTURE(area->width);
    CAPTURE(area->height);
    CHECK(Near(edge(area->x), left.corner.x + left.size.x + line));
    CHECK(Near(edge(area->x + area->width) + line, right.corner.x));
    CHECK(Near(edge(area->y), places.barHeight));
    CHECK(Near(edge(area->y + area->height) + line, bottom.corner.y));
    CHECK(Near(edge(area->x), bottom.corner.x));
    CHECK(Near(edge(area->width), bottom.size.x));

    // Closed, the panel of the left gives its place to the area, which then starts at the edge of the target.
    ChooseLine(fixture, places, 0);
    fixture.Frame();
    const auto wider = fixture.shell.SceneArea();
    REQUIRE(wider.has_value());
    CHECK(wider->x == 0);
    CHECK(Near(edge(wider->x + wider->width) + line, right.corner.x));
    CHECK(wider->y == area->y);
    CHECK(wider->height == area->height);
}

TEST_CASE("[0005-CA-15] without panels, the scene area is the whole target under the menu") {
    ShellFixture fixture;
    const MenuPlaces places = MeasureMenu(fixture);
    fixture.Frames(2);
    const auto area = fixture.shell.SceneArea();
    REQUIRE(area.has_value());
    CHECK(area->x == 0);
    CHECK(Near(static_cast<float>(area->y), places.barHeight));
    CHECK(area->width == static_cast<std::int32_t>(kTarget.width));
    CHECK(area->y + area->height == static_cast<std::int32_t>(kTarget.height));
}

TEST_CASE("[0008-CA-11] each tool chooses the share of each side of its default arrangement") {
    // Each share is another number, and none is the one of a tool that chooses nothing.
    constexpr SideShares kShares{
        .left = 0.25F, .right = 0.3F, .bottom = 0.2F, .lowerLeft = 0.5F, .lowerRight = 0.7F};
    ShellFixture fixture(WithShares(kShares));
    WindowSight left;
    WindowSight right;
    WindowSight bottom;
    WindowSight lowerLeft;
    WindowSight lowerRight;
    WindowSight center;
    // Added out of the order of the cuts: the side, not the order, decides where each one goes.
    fixture.Add("Center Panel", PanelSide::Center, center);
    fixture.Add("Lower Right Panel", PanelSide::LowerRight, lowerRight);
    fixture.Add("Bottom Panel", PanelSide::Bottom, bottom);
    fixture.Add("Right Panel", PanelSide::Right, right);
    fixture.Add("Lower Left Panel", PanelSide::LowerLeft, lowerLeft);
    fixture.Add("Left Panel", PanelSide::Left, left);
    const MenuPlaces places = MeasureMenu(fixture);
    fixture.Frames(2);
    for (const WindowSight* sight : {&left, &right, &bottom, &lowerLeft, &lowerRight, &center}) {
        REQUIRE(fixture.DrewLast(*sight));
        CHECK(sight->docked);
    }

    const float height = kTargetHeight - places.barHeight;
    CHECK(IsShare(left.size.x, kShares.left, kTargetWidth));
    CHECK(IsShare(right.size.x, kShares.right, kTargetWidth));
    CHECK(IsShare(bottom.size.y, kShares.bottom, kTargetHeight));
    CHECK(IsShare(lowerLeft.size.y, kShares.lowerLeft, height));
    CHECK(IsShare(lowerRight.size.y, kShares.lowerRight, height));

    // Each one on its side, with the center in what they leave.
    const float line = ImGui::GetStyle().DockingSeparatorSize;
    CHECK(Near(left.corner.x, 0.0F));
    CHECK(Near(left.corner.y, places.barHeight));
    CHECK(Near(lowerLeft.corner.x, 0.0F));
    CHECK(Near(lowerLeft.corner.y, left.corner.y + left.size.y + line));
    CHECK(Near(right.corner.x + right.size.x, kTargetWidth));
    CHECK(Near(right.corner.y, places.barHeight));
    CHECK(Near(lowerRight.corner.x, right.corner.x));
    CHECK(Near(lowerRight.corner.y, right.corner.y + right.size.y + line));
    CHECK(Near(center.corner.x, left.size.x + line));
    CHECK(Near(center.corner.y, places.barHeight));
    CHECK(Near(center.corner.x + center.size.x + line, right.corner.x));
    CHECK(Near(bottom.corner.x, center.corner.x));
    CHECK(Near(bottom.size.x, center.size.x));
    CHECK(Near(bottom.corner.y, center.corner.y + center.size.y + line));
    CHECK(Near(bottom.corner.y + bottom.size.y, kTargetHeight));
}

TEST_CASE(
    "[0008-CA-11] the panels of the lower right side go under those of the right side, as wide as them, "
    "and take the whole right side when it has no other panels") {
    {
        ShellFixture fixture;
        WindowSight upper;
        WindowSight lower;
        WindowSight left;
        fixture.Add("Lower Panel", PanelSide::LowerRight, lower);
        fixture.Add("Right Panel", PanelSide::Right, upper);
        fixture.Add("Left Panel", PanelSide::Left, left);
        const MenuPlaces places = MeasureMenu(fixture);
        fixture.Frames(2);
        REQUIRE(fixture.DrewLast(upper));
        REQUIRE(fixture.DrewLast(lower));
        CHECK(upper.docked);
        CHECK(lower.docked);

        const float line = ImGui::GetStyle().DockingSeparatorSize;
        CHECK(Near(upper.corner.x + upper.size.x, kTargetWidth));
        CHECK(Near(lower.corner.x, upper.corner.x));
        CHECK(Near(lower.size.x, upper.size.x));
        CHECK(Near(upper.corner.y, places.barHeight));
        CHECK(Near(lower.corner.y, upper.corner.y + upper.size.y + line));
        CHECK(Near(lower.corner.y + lower.size.y, kTargetHeight));
        // The shares of a tool that chooses nothing: a fifth of the width, and two fifths of the height.
        CHECK(IsShare(upper.size.x, 0.2F, kTargetWidth));
        CHECK(IsShare(lower.size.y, 0.4F, kTargetHeight - places.barHeight));

        // The scene area ends where the right side starts.
        const nexum::render::ClipRect area = SceneAreaOf(fixture);
        CHECK(Near(static_cast<float>(area.x + area.width) + line, upper.corner.x));
    }

    ShellFixture fixture;
    WindowSight lower;
    WindowSight left;
    fixture.Add("Lower Panel", PanelSide::LowerRight, lower);
    fixture.Add("Left Panel", PanelSide::Left, left);
    const MenuPlaces places = MeasureMenu(fixture);
    fixture.Frames(2);
    REQUIRE(fixture.DrewLast(lower));
    CHECK(lower.docked);
    CHECK(Near(lower.corner.x + lower.size.x, kTargetWidth));
    CHECK(Near(lower.corner.y, places.barHeight));
    CHECK(Near(lower.corner.y + lower.size.y, kTargetHeight));
    CHECK(IsShare(lower.size.x, 0.2F, kTargetWidth));
}

TEST_CASE("[0008-CA-11] a panel in the center covers the scene and has the pointer, and the scene and the "
          "pointer come back while it is closed") {
    ShellFixture fixture;
    WindowSight left;
    WindowSight center;
    fixture.Add("Left Panel", PanelSide::Left, left);
    fixture.Add("Center Panel", PanelSide::Center, center);
    const MenuPlaces places = MeasureMenu(fixture);
    // No part of the target is left to the scene, from the first frame on.
    CHECK(IsEmpty(SceneAreaOf(fixture)));
    fixture.Frames(2);
    REQUIRE(fixture.DrewLast(center));
    CHECK(center.docked);
    const float line = ImGui::GetStyle().DockingSeparatorSize;
    CHECK(Near(center.corner.x, left.size.x + line));
    CHECK(Near(center.corner.y, places.barHeight));
    CHECK(Near(center.corner.x + center.size.x, kTargetWidth));
    CHECK(Near(center.corner.y + center.size.y, kTargetHeight));
    CHECK(IsEmpty(SceneAreaOf(fixture)));

    const Vec2 middle = MiddleOf(center);
    Event wheel;
    wheel.kind = EventKind::WheelTurned;
    wheel.pointer = middle;
    wheel.wheel = Vec2{0.0F, 1.0F};
    CHECK(Click(fixture, middle) == EventUse::Shell);
    CHECK(fixture.shell.OnEvent(PointerAt(middle)) == EventUse::Shell);
    CHECK(fixture.shell.OnEvent(wheel) == EventUse::Shell);
    fixture.Frame();

    // Closed, the panel leaves the center to the scene, in the place that it covered, already in the frame
    // that closes it.
    ChooseLine(fixture, places, 1);
    REQUIRE_FALSE(fixture.shell.IsPanelOpen("Center Panel"));
    const nexum::render::ClipRect area = SceneAreaOf(fixture);
    CHECK(Near(static_cast<float>(area.x), center.corner.x));
    CHECK(Near(static_cast<float>(area.y), center.corner.y));
    CHECK(Near(static_cast<float>(area.width), center.size.x));
    CHECK(Near(static_cast<float>(area.height), center.size.y));
    // ImGui says where the pointer is by the windows of the frame before.
    fixture.Frame();
    CHECK(Click(fixture, middle) == EventUse::Program);
    CHECK(fixture.shell.OnEvent(wheel) == EventUse::Program);
    fixture.Frame();

    // Opened again, it goes back to the center.
    ChooseLine(fixture, places, 1);
    fixture.Frame();
    REQUIRE(fixture.DrewLast(center));
    CHECK(center.docked);
    CHECK(Near(MiddleOf(center).x, middle.x));
    CHECK(IsEmpty(SceneAreaOf(fixture)));
    CHECK(Click(fixture, middle) == EventUse::Shell);
}

TEST_CASE("[0008-CA-11] a panel in the center without other panels takes the whole target under the menu") {
    ShellFixture fixture;
    WindowSight center;
    fixture.Add("Center Panel", PanelSide::Center, center);
    const MenuPlaces places = MeasureMenu(fixture);
    fixture.Frames(2);
    REQUIRE(fixture.DrewLast(center));
    CHECK(center.docked);
    CHECK(Near(center.corner.x, 0.0F));
    CHECK(Near(center.corner.y, places.barHeight));
    CHECK(Near(center.size.x, kTargetWidth));
    CHECK(Near(center.corner.y + center.size.y, kTargetHeight));
    CHECK(IsEmpty(SceneAreaOf(fixture)));
}

TEST_CASE("[0008-CA-11] a panel dragged out of the center leaves it to the scene, and goes back when it is "
          "dropped there") {
    ShellFixture fixture;
    WindowSight left;
    WindowSight center;
    fixture.Add("Left Panel", PanelSide::Left, left);
    fixture.Add("Center Panel", PanelSide::Center, center);
    fixture.Frames(3);
    const Vec2 middle = MiddleOf(center);
    const Vec2 overLeft = MiddleOf(left);

    // Dropped over another panel, away from the marks that dock it there, the window floats.
    const Vec2 floating{overLeft.x, kTargetHeight - 40.0F};
    HoldAndMove(fixture, TitleOf(center), floating);
    Release(fixture, floating);
    REQUIRE(fixture.DrewLast(center));
    CHECK_FALSE(center.docked);
    CHECK_FALSE(IsEmpty(SceneAreaOf(fixture)));
    CHECK(fixture.shell.IsPanelOpen("Center Panel"));

    HoldAndMove(fixture, TitleOf(center), middle);
    CHECK_FALSE(center.docked);
    Release(fixture, middle);
    REQUIRE(fixture.DrewLast(center));
    CHECK(center.docked);
    CHECK(Near(MiddleOf(center).x, middle.x));
    CHECK(Near(MiddleOf(center).y, middle.y));
    CHECK(IsEmpty(SceneAreaOf(fixture)));
}

TEST_CASE("[0008-CA-11] without a panel of the center, a panel dropped there floats, and the center stays "
          "with the scene, as before") {
    ShellFixture fixture;
    WindowSight left;
    WindowSight right;
    fixture.Add("Left Panel", PanelSide::Left, left);
    fixture.Add("Right Panel", PanelSide::Right, right);
    fixture.Frames(3);
    const nexum::render::ClipRect before = SceneAreaOf(fixture);
    REQUIRE_FALSE(IsEmpty(before));
    // While the right panel is dragged, the center goes up to the right edge of the target.
    const Vec2 middle{(static_cast<float>(before.x) + kTargetWidth) / 2.0F,
                      static_cast<float>(before.y) + (static_cast<float>(before.height) / 2.0F)};

    HoldAndMove(fixture, TitleOf(right), middle);
    const nexum::render::ClipRect during = SceneAreaOf(fixture);
    CHECK(during.x == before.x);
    CHECK(during.x + during.width == static_cast<std::int32_t>(kTarget.width));
    Release(fixture, middle);
    REQUIRE(fixture.DrewLast(right));
    CHECK_FALSE(right.docked);
    const nexum::render::ClipRect after = SceneAreaOf(fixture);
    CHECK(after.x == during.x);
    CHECK(after.width == during.width);
    CHECK(after.height == before.height);
}

TEST_CASE("[0008-CA-11] a tool that chooses a share or a name of a file outside the rules has no shell, and "
          "the reason says which") {
    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log(sink);
    const auto refusal = [&log](const ToolArrangement& arrangement) {
        const Result<ToolShell> made = ToolShell::Create(log, arrangement);
        REQUIRE_FALSE(made.has_value());
        return made.error().message;
    };

    SUBCASE("a share that is not more than 0 and less than 1") {
        const auto refusedShare = [&refusal](float SideShares::* share, std::string_view side) {
            for (const float value : {0.0F, -0.1F, 1.0F, 1.5F, std::numeric_limits<float>::quiet_NaN(),
                                      std::numeric_limits<float>::infinity()}) {
                CAPTURE(value);
                SideShares shares;
                shares.*share = value;
                CHECK(refusal(WithShares(shares)) ==
                      "the share of the " + std::string(side) +
                          " in the arrangement is not more than 0 and less than 1");
            }
        };
        refusedShare(&SideShares::left, "left side");
        refusedShare(&SideShares::right, "right side");
        refusedShare(&SideShares::bottom, "bottom");
        refusedShare(&SideShares::lowerLeft, "lower left side");
        refusedShare(&SideShares::lowerRight, "lower right side");
    }
    SUBCASE("two sides that leave nothing to the center") {
        SideShares shares;
        shares.left = 0.5F;
        shares.right = 0.5F;
        CHECK(refusal(WithShares(shares)) ==
              "the left and the right side of the arrangement leave nothing of the width to the center");
        shares.right = 0.49F;
        CHECK(ToolShell::Create(log, WithShares(shares)).has_value());
    }
    SUBCASE("a name that is not one of a file of an arrangement, or is a path") {
        for (const std::string_view name :
             {std::string_view{""}, std::string_view{"-layout.ini"}, std::string_view{"--layout.ini"},
              std::string_view{"layout.ini"}, std::string_view{"first"}, std::string_view{"first-layout"},
              std::string_view{"first.ini"}, std::string_view{"first-layout.txt"},
              std::string_view{"first-layout.ini.new"}, std::string_view{"First-layout.ini"},
              std::string_view{"first_tool-layout.ini"}, std::string_view{"first tool-layout.ini"},
              std::string_view{"folder/first-layout.ini"}, std::string_view{"folder\\first-layout.ini"},
              std::string_view{"../first-layout.ini"}, std::string_view{"/first-layout.ini"},
              std::string_view{"c:first-layout.ini"}, std::string_view{"first\xC3\xA9-layout.ini"},
              std::string_view{"first\0-layout.ini", 17}}) {
            CAPTURE(name);
            ToolArrangement arrangement;
            arrangement.fileName = name;
            CHECK(refusal(arrangement) ==
                  "the name of the file of the arrangement, \"" + std::string(name) +
                      "\", must be lowercase ASCII letters, digits and hyphens, starting with a letter or a "
                      "digit, and then \"-layout.ini\"");
        }
        for (const std::string_view name :
             {std::string_view{"first-layout.ini"}, std::string_view{"2-layout.ini"},
              std::string_view{"first-tool-2-layout.ini"}}) {
            CAPTURE(name);
            ToolArrangement arrangement;
            arrangement.fileName = name;
            CHECK(ToolShell::Create(log, arrangement).has_value());
        }
    }
}

// The panel through which the scene is seen, and the panel that the tool brings to the front (the map tool of
// slice 10 needs both, for its CA-20; what is seen in the image is tested there, with a ground).
namespace {

constexpr PanelEntry kSceneEntry{
    .name = "Scene Panel", .title = "Scene Panel", .side = PanelSide::Center, .showsScene = true};

// A panel that leaves to the scene what is left of its window under a line of text.
class ScenePanel final : public nexum::authoring::Panel {
public:
    ScenePanel(WindowSight& sight, const int& frame) : m_sight(&sight), m_frame(&frame) {}

    void Draw() override {
        ImGui::TextUnformatted("A line over the scene");
        const ImVec2 corner = ImGui::GetCursorScreenPos();
        const ImVec2 room = ImGui::GetContentRegionAvail();
        ImGui::InvisibleButton("scene", room);
        m_area = {.x = static_cast<std::int32_t>(corner.x),
                  .y = static_cast<std::int32_t>(corner.y),
                  .width = static_cast<std::int32_t>(room.x),
                  .height = static_cast<std::int32_t>(room.y)};
        nexum::authoring_tests::SeeWindow(*m_sight, *m_frame);
    }
    [[nodiscard]] nexum::render::ClipRect SceneArea() const noexcept override { return m_area; }

private:
    WindowSight* m_sight;
    const int* m_frame;
    nexum::render::ClipRect m_area;
};

// A shell with a panel at the left and two in the center, the first of which shows the scene.
struct SceneFixture {
    ShellFixture fixture;
    WindowSight left;
    WindowSight scene;
    WindowSight cover;

    SceneFixture() {
        fixture.Add("Left Panel", PanelSide::Left, left);
        const Result<void> added =
            fixture.shell.AddPanel(kSceneEntry, std::make_unique<ScenePanel>(scene, fixture.frame));
        REQUIRE_MESSAGE(added.has_value(), (added ? "" : added.error().message));
        fixture.Add("Cover Panel", PanelSide::Center, cover);
    }

    // Whether the scene is seen in the window of its panel, and in nothing else.
    void CheckSceneIsSeen() const {
        CHECK(fixture.DrewLast(scene));
        CHECK_FALSE(fixture.DrewLast(cover));
        CHECK(fixture.shell.IsPanelSeen("Scene Panel"));
        CHECK_FALSE(fixture.shell.IsPanelSeen("Cover Panel"));
        const nexum::render::ClipRect area = SceneAreaOf(fixture);
        REQUIRE_FALSE(IsEmpty(area));
        CHECK(static_cast<float>(area.x) > scene.corner.x);
        // Under the tabs and the line of text.
        CHECK(static_cast<float>(area.y) > scene.corner.y + ImGui::GetFrameHeight());
        CHECK(static_cast<float>(area.x + area.width) < scene.corner.x + scene.size.x);
        CHECK(static_cast<float>(area.y + area.height) < scene.corner.y + scene.size.y);
    }
    void CheckSceneIsCovered() const {
        CHECK(fixture.DrewLast(cover));
        CHECK_FALSE(fixture.DrewLast(scene));
        CHECK_FALSE(fixture.shell.IsPanelSeen("Scene Panel"));
        CHECK(fixture.shell.IsPanelSeen("Cover Panel"));
        CHECK(IsEmpty(SceneAreaOf(fixture)));
    }
};

} // namespace

TEST_CASE("the scene is seen through its panel, while its tab is in front, and the panel has the pointer") {
    SceneFixture tools;
    tools.fixture.shell.BringToFront("Scene Panel");
    tools.fixture.Frames(3);
    tools.CheckSceneIsSeen();
    CHECK(tools.scene.docked);
    CHECK(Near(tools.scene.corner.x + tools.scene.size.x, kTargetWidth));
    CHECK(Near(tools.scene.corner.y + tools.scene.size.y, kTargetHeight));
    const Vec2 middle = MiddleOf(tools.scene);
    CHECK(Click(tools.fixture, middle) == EventUse::Shell);

    tools.fixture.shell.BringToFront("Cover Panel");
    tools.fixture.Frames(2);
    tools.CheckSceneIsCovered();
    CHECK(Near(MiddleOf(tools.cover).x, middle.x));
    // A panel of another place in front changes nothing here, and neither does a name that is not there.
    tools.fixture.shell.BringToFront("Left Panel");
    tools.fixture.Frames(2);
    tools.CheckSceneIsCovered();
    tools.fixture.shell.BringToFront("Panel That Is Not There");
    tools.fixture.Frames(2);
    tools.CheckSceneIsCovered();
    tools.fixture.shell.BringToFront("Scene Panel");
    tools.fixture.Frames(2);
    tools.CheckSceneIsSeen();
}

TEST_CASE("without its panel, the scene is seen in the center only while no other panel covers it") {
    SceneFixture tools;
    tools.fixture.shell.BringToFront("Scene Panel");
    const MenuPlaces places = MeasureMenu(tools.fixture);
    tools.fixture.Frames(2);
    // The lines of the menu: the left one, the one of the scene and the one that covers it.
    ChooseLine(tools.fixture, places, 1);
    REQUIRE_FALSE(tools.fixture.shell.IsPanelOpen("Scene Panel"));
    // Closed, it is not opened by being asked to the front.
    tools.fixture.shell.BringToFront("Scene Panel");
    tools.fixture.Frames(2);
    CHECK_FALSE(tools.fixture.shell.IsPanelOpen("Scene Panel"));
    tools.CheckSceneIsCovered();
    ChooseLine(tools.fixture, places, 2);
    tools.fixture.Frames(2);
    const nexum::render::ClipRect area = SceneAreaOf(tools.fixture);
    CHECK(Near(static_cast<float>(area.x), tools.cover.corner.x));
    CHECK(Near(static_cast<float>(area.width), tools.cover.size.x));
    CHECK(Near(static_cast<float>(area.y + area.height), kTargetHeight));
}

TEST_CASE("the panel of the scene is not dragged out of its place, as another panel of the center is") {
    SceneFixture tools;
    const auto dragOut = [&tools](const char* name, WindowSight& sight) {
        tools.fixture.shell.BringToFront(name);
        tools.fixture.Frames(3);
        REQUIRE(tools.fixture.DrewLast(sight));
        // The tabs start after the button of the menu of the window, in the order of the panels.
        const float letters = ImGui::CalcTextSize("Scene Panel").x;
        const float tab = std::string_view(name) == "Scene Panel" ? 0.5F : 1.6F;
        const Vec2 from{sight.corner.x + ImGui::GetFrameHeight() + (letters * tab),
                        sight.corner.y + (ImGui::GetFrameHeight() / 2.0F)};
        const Vec2 to{MiddleOf(tools.left).x, kTargetHeight - 40.0F};
        HoldAndMove(tools.fixture, from, to);
        Release(tools.fixture, to);
    };
    dragOut("Scene Panel", tools.scene);
    CHECK(tools.scene.docked);
    tools.CheckSceneIsSeen();
    dragOut("Cover Panel", tools.cover);
    CHECK_FALSE(tools.cover.docked);
    CHECK(tools.fixture.DrewLast(tools.scene));
    CHECK(tools.scene.docked);
}

TEST_CASE("an arrangement kept before the panel of the scene existed gets it in the center") {
    ShellFixture before;
    WindowSight left;
    WindowSight cover;
    before.Add("Left Panel", PanelSide::Left, left);
    before.Add("Cover Panel", PanelSide::Center, cover);
    before.Frames(3);
    const std::string kept = before.shell.LayoutText();

    SceneFixture tools;
    const Result<void> taken = tools.fixture.shell.TakeLayout(kept);
    REQUIRE_MESSAGE(taken.has_value(), (taken ? "" : taken.error().message));
    tools.fixture.shell.BringToFront("Scene Panel");
    tools.fixture.Frames(4);
    tools.CheckSceneIsSeen();
    CHECK(tools.scene.docked);
    CHECK(Near(tools.scene.corner.x, cover.corner.x));
    CHECK(Near(tools.scene.size.x, cover.size.x));

    // The tool that opens again is with the tab that it asks for, and without asking, with the one that was
    // left in front.
    tools.fixture.shell.BringToFront("Cover Panel");
    tools.fixture.Frames(2);
    const std::string covered = tools.fixture.shell.LayoutText();
    SceneFixture asked;
    REQUIRE(asked.fixture.shell.TakeLayout(covered).has_value());
    asked.fixture.shell.BringToFront("Scene Panel");
    asked.fixture.Frames(3);
    asked.CheckSceneIsSeen();
    SceneFixture left2;
    REQUIRE(left2.fixture.shell.TakeLayout(covered).has_value());
    left2.fixture.Frames(3);
    left2.CheckSceneIsCovered();
}

TEST_CASE("a shell has at most one panel of the scene") {
    SceneFixture tools;
    WindowSight other;
    CheckRefused(
        tools.fixture.shell.AddPanel(
            PanelEntry{.name = "Other", .title = "Other", .side = PanelSide::Center, .showsScene = true},
            std::make_unique<ScenePanel>(other, tools.fixture.frame)),
        "the scene is already seen through the panel \"Scene Panel\", so not through \"Other\" too");
}
