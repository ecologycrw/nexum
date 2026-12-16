// The draw bridge of the shell of slice 5 (CA-14 and CA-15): what ImGui draws becomes the overlay of the
// Render module, drawn over a scene in a target without a window, and the textures of ImGui go to the texture
// store. The tests draw the panels with ImGui themselves, through the single header of the module (ADR 0049),
// on the real graphics card: a hardware one on the developer's computer and a software one on the CI
// machines.
#include <doctest/doctest.h>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Authoring/GuiTexture.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Platform/VideoSystem.hpp"
#include "Nexum/Platform/Window.hpp"
#include "Nexum/Render/GpuDevice.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/OffscreenTarget.hpp"
#include "Nexum/Render/OverlayList.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/TextureStore.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/Time/Seconds.hpp"

using nexum::authoring::GuiTexture;
using nexum::authoring::ToolShell;
using nexum::core::Image;
using nexum::core::Result;
using nexum::core::Rgba8;
using nexum::debug::Logger;
using nexum::platform::PixelSize;
using nexum::platform::VideoSystem;
using nexum::render::ClipRect;
using nexum::render::GpuDevice;
using nexum::render::GpuDeviceOptions;
using nexum::render::MeshStore;
using nexum::render::OffscreenTarget;
using nexum::render::OverlayCommand;
using nexum::render::OverlayList;
using nexum::render::SceneList;
using nexum::render::TargetSize;
using nexum::render::TextureHandle;
using nexum::render::TextureSize;
using nexum::render::TextureStore;
using nexum::test_support::MemoryLogSink;
using nexum::time::Seconds;

// A clip rectangle in the messages of the tests, as (x, y, width, height).
template <>
struct doctest::StringMaker<ClipRect> {
    static doctest::String convert(const ClipRect& clip) {
        const std::string text = "(" + std::to_string(clip.x) + ", " + std::to_string(clip.y) + ", " +
                                 std::to_string(clip.width) + ", " + std::to_string(clip.height) + ")";
        return doctest::String(text.c_str());
    }
};

namespace {

constexpr std::uint32_t kWidth = 256;
constexpr std::uint32_t kHeight = 192;
constexpr PixelSize kTarget{.width = kWidth, .height = kHeight};
constexpr Seconds kFrameTime{1.0 / 60.0};
// Room for every texture ImGui makes in a frame in which its atlas grows more than once.
constexpr std::uint32_t kStoreRoom = 32;

constexpr Rgba8 kBlack{.r = 0, .g = 0, .b = 0, .a = 255};
constexpr Rgba8 kGreen{.r = 0, .g = 255, .b = 0, .a = 255};
constexpr Rgba8 kPanelColor{.r = 51, .g = 102, .b = 153, .a = 255};
constexpr Rgba8 kTextColor{.r = 255, .g = 255, .b = 0, .a = 255};

// The panel of the tests: from (32, 32) to (192, 128) of the target, with its text from (40, 40), inside the
// padding of ImGui.
const ImVec2 kPanelCorner{32.0F, 32.0F};
const ImVec2 kPanelSize{160.0F, 96.0F};

// Every printable letter of ASCII.
constexpr std::string_view kAllLetters =
    " !\"#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`abcdefghijklmnopqrstuvwxyz{|}~";

template <typename Value>
[[nodiscard]] Value Require(Result<Value> result) {
    REQUIRE_MESSAGE(result.has_value(), (result ? "" : result.error().message));
    return std::move(*result);
}

[[nodiscard]] GpuDevice StartDevice(const VideoSystem& video) {
    return Require(GpuDevice::Create(video, GpuDeviceOptions{}));
}

// What the drawing tests share: the video system, the device and what it makes, in the order the engine
// requires, then the shell, destroyed first. The shell draws with the store into the target.
struct DrawFixture {
    explicit DrawFixture(std::uint32_t storeRoom = kStoreRoom)
        : device(StartDevice(video)), meshes(Require(MeshStore::Create(device, 1))),
          textures(Require(TextureStore::Create(device, storeRoom))),
          target(Require(OffscreenTarget::Create(device, TargetSize{.width = kWidth, .height = kHeight}))) {}

    VideoSystem video = Require(VideoSystem::Start());
    GpuDevice device;
    MeshStore meshes;
    TextureStore textures;
    OffscreenTarget target;
    OverlayList overlay;
    MemoryLogSink sink;
    Logger log{sink};
    ToolShell shell{log};
};

[[nodiscard]] ImVec4 GuiColor(Rgba8 color) {
    constexpr float kLevels = 255.0F;
    return ImVec4{static_cast<float>(color.r) / kLevels, static_cast<float>(color.g) / kLevels,
                  static_cast<float>(color.b) / kLevels, static_cast<float>(color.a) / kLevels};
}

// A style with no border, no rounded corner and no transparency, so the pixels inside a panel are its color.
void UsePlainStyle() {
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowBorderSize = 0.0F;
    style.WindowRounding = 0.0F;
    style.Colors[ImGuiCol_WindowBg] = GuiColor(kPanelColor);
    style.Colors[ImGuiCol_Text] = GuiColor(kTextColor);
}

// Starts a panel of the tests, with no title bar, edge or scroll bar, at a fixed place. ImGui::End ends it.
void BeginPanel(const char* name, ImVec2 corner, ImVec2 size) {
    ImGui::SetNextWindowPos(corner, ImGuiCond_Always);
    ImGui::SetNextWindowSize(size, ImGuiCond_Always);
    ImGui::Begin(name, nullptr, ImGuiWindowFlags_NoDecoration);
}

// One frame of the shell, in which `panels` draws with ImGui, and what its drawing said.
Result<void> DrawFrame(DrawFixture& fixture, const auto& panels) {
    fixture.shell.BeginFrame(kTarget, kFrameTime);
    panels();
    return fixture.shell.EndFrame(fixture.textures, fixture.overlay);
}

// One frame with the panel of the tests and a line of text in it, which ends well.
void DrawText(DrawFixture& fixture, std::string_view text) {
    const auto drawn = DrawFrame(fixture, [text] {
        BeginPanel("Panel", kPanelCorner, kPanelSize);
        ImGui::TextUnformatted(text.data(), text.data() + text.size());
        ImGui::End();
    });
    REQUIRE_MESSAGE(drawn.has_value(), (drawn ? "" : drawn.error().message));
}

// The texture all the commands of the overlay draw, which is the atlas of the letters when no panel draws an
// image.
[[nodiscard]] TextureHandle TextureOfAll(const OverlayList& overlay) {
    REQUIRE_FALSE(overlay.Commands().empty());
    const TextureHandle first = overlay.Commands().front().texture;
    for (const OverlayCommand& command : overlay.Commands()) {
        CHECK(command.texture == first);
    }
    return first;
}

[[nodiscard]] TextureSize SizeIn(const TextureStore& textures, TextureHandle texture) {
    const std::optional<TextureSize> size = textures.SizeOf(texture);
    REQUIRE(size.has_value());
    return *size;
}

[[nodiscard]] Image DrawAndRead(DrawFixture& fixture) {
    const SceneList scene(kBlack);
    const auto drawn = fixture.target.DrawScene(scene, fixture.meshes, fixture.textures, fixture.overlay);
    REQUIRE_MESSAGE(drawn.has_value(), (drawn ? "" : drawn.error().message));
    return Require(fixture.target.ReadImage());
}

// Whether two pixels differ by at most one level in each channel, as the GPUs round.
[[nodiscard]] bool Close(Rgba8 actual, Rgba8 expected) {
    const auto withinOne = [](std::uint8_t one, std::uint8_t other) {
        const int difference = int{one} - int{other};
        return difference <= 1 && difference >= -1;
    };
    return withinOne(actual.r, expected.r) && withinOne(actual.g, expected.g) &&
           withinOne(actual.b, expected.b) && withinOne(actual.a, expected.a);
}

void CheckOverlayEmpty(const OverlayList& overlay) {
    CHECK(overlay.Commands().empty());
    CHECK(overlay.Vertices().empty());
    CHECK(overlay.Indices().empty());
}

void DoNothing(const ImDrawList* /*list*/, const ImDrawCmd* /*command*/) {}

} // namespace

TEST_CASE("[0005-CA-15] a panel of ImGui is drawn over the scene in a target without a window") {
    DrawFixture fixture;
    UsePlainStyle();
    ImVec2 textCorner;
    ImVec2 textEnd;
    const auto drawn = DrawFrame(fixture, [&textCorner, &textEnd] {
        BeginPanel("Panel", kPanelCorner, kPanelSize);
        ImGui::TextUnformatted("Nexum");
        textCorner = ImGui::GetItemRectMin();
        textEnd = ImGui::GetItemRectMax();
        ImGui::End();
        // A second panel, with a list of ImGui of its own, whose vertices and indices come after those of the
        // first one in the overlay.
        BeginPanel("Second", ImVec2{200.0F, 140.0F}, ImVec2{48.0F, 40.0F});
        ImGui::End();
    });
    REQUIRE_MESSAGE(drawn.has_value(), (drawn ? "" : drawn.error().message));
    CHECK(fixture.textures.Count() == 1);

    const Image image = DrawAndRead(fixture);
    // The panel covers the pixels from (32, 32) to (191, 127), the second one those from (200, 140) to
    // (247, 179), and the scene is around them.
    CHECK(Close(image.At(32, 32), kPanelColor));
    CHECK(Close(image.At(191, 127), kPanelColor));
    CHECK(Close(image.At(150, 110), kPanelColor));
    CHECK(Close(image.At(200, 140), kPanelColor));
    CHECK(Close(image.At(247, 179), kPanelColor));
    CHECK(image.At(31, 31) == kBlack);
    CHECK(image.At(192, 128) == kBlack);
    CHECK(image.At(199, 139) == kBlack);
    CHECK(image.At(248, 180) == kBlack);
    CHECK(image.At(240, 188) == kBlack);
    // The letters are the color of the text, with the panel between them: the atlas of the letters reached
    // the GPU, and each letter takes its own part of it.
    REQUIRE(textCorner.x >= 32.0F);
    REQUIRE(textEnd.x <= 192.0F);
    int letterPixels = 0;
    int panelPixels = 0;
    for (auto y = static_cast<std::uint32_t>(textCorner.y); y < static_cast<std::uint32_t>(textEnd.y); ++y) {
        for (auto x = static_cast<std::uint32_t>(textCorner.x); x < static_cast<std::uint32_t>(textEnd.x);
             ++x) {
            letterPixels += Close(image.At(x, y), kTextColor) ? 1 : 0;
            panelPixels += Close(image.At(x, y), kPanelColor) ? 1 : 0;
        }
    }
    CHECK(letterPixels > 0);
    CHECK(panelPixels > letterPixels);
}

TEST_CASE(
    "[0005-CA-14] the atlas of the letters is sent to the store again only when ImGui adds letters to it") {
    DrawFixture fixture;
    DrawText(fixture, "abc");
    const TextureHandle first = TextureOfAll(fixture.overlay);
    const TextureSize firstSize = SizeIn(fixture.textures, first);
    CHECK(fixture.textures.Count() == 1);

    // A frame like the one before sends nothing.
    for (int frame = 0; frame < 3; ++frame) {
        DrawText(fixture, "abc");
        CHECK(TextureOfAll(fixture.overlay) == first);
        CHECK(fixture.textures.Count() == 1);
    }

    // New letters fit in the atlas: it is sent again, whole, as a new texture, and the old one is released.
    DrawText(fixture, "abc xyz");
    const TextureHandle second = TextureOfAll(fixture.overlay);
    CHECK(second != first);
    CHECK_FALSE(fixture.textures.SizeOf(first).has_value());
    CHECK(SizeIn(fixture.textures, second) == firstSize);
    CHECK(fixture.textures.Count() == 1);
    DrawText(fixture, "abc xyz");
    CHECK(TextureOfAll(fixture.overlay) == second);

    // So many large letters that the atlas has no room: ImGui makes a larger texture, which the store gets,
    // and destroys the old one at the next frame.
    const auto largeLetters = [] {
        BeginPanel("Panel", kPanelCorner, kPanelSize);
        ImGui::PushFont(nullptr, 96.0F);
        ImGui::TextUnformatted(kAllLetters.data(), kAllLetters.data() + kAllLetters.size());
        ImGui::PopFont();
        ImGui::End();
    };
    const auto grown = DrawFrame(fixture, largeLetters);
    REQUIRE_MESSAGE(grown.has_value(), (grown ? "" : grown.error().message));
    const auto settled = DrawFrame(fixture, largeLetters);
    REQUIRE_MESSAGE(settled.has_value(), (settled ? "" : settled.error().message));
    const TextureHandle third = TextureOfAll(fixture.overlay);
    const TextureSize thirdSize = SizeIn(fixture.textures, third);
    CHECK(thirdSize.width * thirdSize.height > firstSize.width * firstSize.height);
    CHECK_FALSE(fixture.textures.SizeOf(second).has_value());
    CHECK(fixture.textures.Count() == 1);
    // Drawn again, nothing is sent.
    const auto again = DrawFrame(fixture, largeLetters);
    REQUIRE_MESSAGE(again.has_value(), (again ? "" : again.error().message));
    CHECK(TextureOfAll(fixture.overlay) == third);
}

TEST_CASE("[0005-CA-15] a panel shows a texture of the store, and one that is not in the store is refused") {
    DrawFixture fixture;
    UsePlainStyle();
    const TextureHandle picture = Require(fixture.textures.Upload(Image(1, 1, kGreen)));
    // The image is at (40, 40), inside the padding of the panel, with a side of 32 pixels.
    const auto withPicture = [picture] {
        BeginPanel("Panel", kPanelCorner, kPanelSize);
        ImGui::Image(ImTextureRef(GuiTexture(picture)), ImVec2{32.0F, 32.0F});
        ImGui::End();
    };
    const auto shown = DrawFrame(fixture, withPicture);
    REQUIRE_MESSAGE(shown.has_value(), (shown ? "" : shown.error().message));
    bool pictureDrawn = false;
    for (const OverlayCommand& command : fixture.overlay.Commands()) {
        pictureDrawn = pictureDrawn || command.texture == picture;
    }
    CHECK(pictureDrawn);
    const Image image = DrawAndRead(fixture);
    CHECK(Close(image.At(56, 56), kGreen));

    // A released texture is refused with the reason, and the overlay is left empty, so the frame draws only
    // the scene.
    REQUIRE(fixture.textures.Release(picture));
    const auto refused = DrawFrame(fixture, withPicture);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().message == "ImGui draws a texture that is not in the store");
    CheckOverlayEmpty(fixture.overlay);

    DrawText(fixture, "abc");
    CHECK_FALSE(fixture.overlay.Commands().empty());
}

TEST_CASE(
    "the clip rectangles of the overlay keep the pixels of the target whose centers are inside them, and a "
    "command with no such pixel is left out") {
    DrawFixture fixture;
    const auto drawn = DrawFrame(fixture, [] {
        // ImGui cuts the clip rectangles of its windows to the target itself, but keeps a clip rectangle that
        // a panel gives a list of ImGui as it is. Each rectangle here covers the whole target, with its own
        // clip rectangle, and becomes one command.
        ImDrawList* const list = ImGui::GetForegroundDrawList();
        const auto clipped = [list](ImVec2 corner, ImVec2 end) {
            list->PushClipRect(corner, end, false);
            list->AddRectFilled(ImVec2{0.0F, 0.0F},
                                ImVec2{static_cast<float>(kWidth), static_cast<float>(kHeight)},
                                IM_COL32_WHITE);
            list->PopClipRect();
        };
        // Left of and above the target.
        clipped(ImVec2{-40.0F, -30.0F}, ImVec2{80.0F, 60.0F});
        // Right of and below it.
        clipped(ImVec2{200.0F, 150.0F}, ImVec2{300.0F, 250.0F});
        // Edges between pixels: the center of pixel 10 is at 10.5, on the left edge, and inside; the last
        // column inside is 30, with its center at 30.5; the first row inside is 20, at 20.5; and the last one
        // is 39, as the center of row 40 is on the bottom edge, 40.5, and outside.
        clipped(ImVec2{10.5F, 20.25F}, ImVec2{30.75F, 40.5F});
        // Wholly right of the target, whose width is 256.
        clipped(ImVec2{300.0F, 50.0F}, ImVec2{400.0F, 150.0F});
        // Narrower than a pixel, between two centers.
        clipped(ImVec2{20.0F, 20.0F}, ImVec2{20.4F, 60.0F});
    });
    REQUIRE_MESSAGE(drawn.has_value(), (drawn ? "" : drawn.error().message));

    std::vector<ClipRect> clips;
    for (const OverlayCommand& command : fixture.overlay.Commands()) {
        clips.push_back(command.clip);
    }
    const std::vector<ClipRect> expected{ClipRect{.x = 0, .y = 0, .width = 80, .height = 60},
                                         ClipRect{.x = 200, .y = 150, .width = 56, .height = 42},
                                         ClipRect{.x = 10, .y = 20, .width = 21, .height = 20}};
    CHECK(clips == expected);
}

TEST_CASE("a callback in the drawing of ImGui is refused, and the overlay is left empty") {
    DrawFixture fixture;
    const auto refused = DrawFrame(fixture, [] {
        BeginPanel("Panel", kPanelCorner, kPanelSize);
        ImGui::GetWindowDrawList()->AddCallback(DoNothing, nullptr);
        ImGui::End();
    });
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().message == "ImGui draws a callback, which the overlay cannot hold");
    CheckOverlayEmpty(fixture.overlay);
}

TEST_CASE("a texture of ImGui refused by a full store is asked for again at the next frame") {
    DrawFixture fixture(1);
    const TextureHandle filler = Require(fixture.textures.Upload(Image(1, 1, kGreen)));
    const auto refused = DrawFrame(fixture, [] {
        BeginPanel("Panel", kPanelCorner, kPanelSize);
        ImGui::TextUnformatted("abc");
        ImGui::End();
    });
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().message ==
          "the store refused a texture of ImGui: the texture store is full (1 textures)");
    CheckOverlayEmpty(fixture.overlay);

    REQUIRE(fixture.textures.Release(filler));
    DrawText(fixture, "abc");
    CHECK(fixture.textures.Count() == 1);
    CHECK_FALSE(fixture.overlay.Commands().empty());
}

TEST_CASE("the shell releases its textures from the store, and ImGui asks for them again") {
    DrawFixture fixture;
    // A frame ended without drawing sends nothing.
    fixture.shell.BeginFrame(kTarget, kFrameTime);
    fixture.shell.EndFrame();
    CHECK(fixture.textures.Count() == 0);

    DrawText(fixture, "abc");
    const TextureHandle first = TextureOfAll(fixture.overlay);
    CHECK(fixture.textures.Count() == 1);

    fixture.shell.ReleaseTextures(fixture.textures);
    CHECK(fixture.textures.Count() == 0);
    CHECK_FALSE(fixture.textures.SizeOf(first).has_value());

    DrawText(fixture, "abc");
    CHECK(fixture.textures.Count() == 1);
    CHECK(TextureOfAll(fixture.overlay) != first);
    (void)DrawAndRead(fixture);
}
