#include <doctest/doctest.h>

#include <string>
#include <string_view>
#include <utility>

#include "Nexum/Platform/VideoSystem.hpp"
#include "Nexum/Platform/Window.hpp"

using nexum::platform::VideoSystem;
using nexum::platform::Window;
using nexum::platform::WindowId;
using nexum::platform::WindowOptions;

namespace {

VideoSystem StartVideo() {
    auto video = VideoSystem::Start();
    REQUIRE_MESSAGE(video.has_value(), (video ? "" : video.error().message));
    return std::move(*video);
}

} // namespace

TEST_CASE("a window opens with a drawing area of at least the asked size in pixels") {
    const VideoSystem video = StartVideo();
    const auto window =
        Window::Open(video, WindowOptions{.title = "Nexum window test", .width = 320, .height = 240});
    REQUIRE_MESSAGE(window.has_value(), (window ? "" : window.error().message));

    // A high density screen has more pixels than points, never fewer.
    const auto size = window->SizeInPixels();
    MESSAGE("window drawing area: ", size.width, "x", size.height, " pixels");
    CHECK(size.width >= 320);
    CHECK(size.height >= 240);
    CHECK(window->Native().handle != nullptr);
}

TEST_CASE("[0001-CA-13] a window that opens shows its drawing on the screen") {
    const VideoSystem video = StartVideo();
    const auto window =
        Window::Open(video, WindowOptions{.title = "Nexum visible", .width = 160, .height = 120});
    REQUIRE(window.has_value());
    // Minimizing has no automatic test: the Xvfb of the CI has no window manager (docs/modules/platform.md).
    CHECK(window->IsVisible());
}

TEST_CASE("[0004-CA-16] a window opened hidden does not appear until it is shown") {
    const VideoSystem video = StartVideo();
    auto window = Window::Open(
        video, WindowOptions{.title = "Nexum hidden", .width = 160, .height = 120, .hidden = true});
    REQUIRE_MESSAGE(window.has_value(), (window ? "" : window.error().message));
    CHECK_FALSE(window->IsVisible());
    // A hidden window already has its drawing area, ready for the first frame.
    CHECK(window->SizeInPixels().width >= 160);
    CHECK(window->SizeInPixels().height >= 120);

    const auto shown = window->Show();
    REQUIRE_MESSAGE(shown.has_value(), (shown ? "" : shown.error().message));
    CHECK(window->IsVisible());

    const auto again = window->Show();
    REQUIRE_MESSAGE(again.has_value(), (again ? "" : again.error().message));
    CHECK(window->IsVisible());
}

TEST_CASE("[0004-CA-15] a window takes a new title, and refuses one with a null byte") {
    const VideoSystem video = StartVideo();
    auto window = Window::Open(video, WindowOptions{.title = "Nexum title", .width = 160, .height = 120});
    REQUIRE_MESSAGE(window.has_value(), (window ? "" : window.error().message));
    CHECK(window->Title() == "Nexum title");

    // A view that is not followed by a null byte: only its own 31 bytes become the title.
    constexpr std::string_view kLonger = "MuClient - test/model - loading and more";
    const auto changed = window->SetTitle(kLonger.substr(0, 31));
    REQUIRE_MESSAGE(changed.has_value(), (changed ? "" : changed.error().message));
    CHECK(window->Title() == "MuClient - test/model - loading");

    // The bytes of "é" in UTF-8.
    const auto again = window->SetTitle("chave 4,25 \xC3\xA9");
    REQUIRE_MESSAGE(again.has_value(), (again ? "" : again.error().message));
    CHECK(window->Title() == "chave 4,25 \xC3\xA9");

    const auto refused = window->SetTitle(std::string_view("cut\0here", 8));
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().message == "a window title cannot have a null byte");
    CHECK(window->Title() == "chave 4,25 \xC3\xA9");
}

TEST_CASE("each open window has an id of its own") {
    const VideoSystem video = StartVideo();
    const auto first =
        Window::Open(video, WindowOptions{.title = "Nexum first", .width = 160, .height = 120});
    const auto second =
        Window::Open(video, WindowOptions{.title = "Nexum second", .width = 160, .height = 120});
    REQUIRE(first.has_value());
    REQUIRE(second.has_value());

    CHECK(first->Id() != WindowId{});
    CHECK(second->Id() != WindowId{});
    CHECK(first->Id() != second->Id());
}

TEST_CASE("a window refuses to be resized to an empty or oversized size") {
    const VideoSystem video = StartVideo();
    auto window = Window::Open(video, WindowOptions{.title = "Nexum", .width = 320, .height = 240});
    REQUIRE(window.has_value());
    for (const auto& [width, height] :
         {std::pair{0U, 240U}, std::pair{320U, 0U}, std::pair{320U, Window::kMaxSide + 1}}) {
        CAPTURE(width);
        CAPTURE(height);
        const auto resized = window->Resize(width, height);
        REQUIRE_FALSE(resized.has_value());
        CHECK(resized.error().message == "a window must be between 1 and 16384 points on each side, not " +
                                             std::to_string(width) + "x" + std::to_string(height));
    }
}

TEST_CASE("a window refuses an empty or oversized size") {
    const VideoSystem video = StartVideo();
    for (const auto& [width, height] :
         {std::pair{0U, 240U}, std::pair{320U, 0U}, std::pair{Window::kMaxSide + 1, 240U}}) {
        CAPTURE(width);
        CAPTURE(height);
        const auto window =
            Window::Open(video, WindowOptions{.title = "Nexum", .width = width, .height = height});
        REQUIRE_FALSE(window.has_value());
        CHECK(window.error().message == "a window must be between 1 and 16384 points on each side, not " +
                                            std::to_string(width) + "x" + std::to_string(height));
    }
}
