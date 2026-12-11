#include <doctest/doctest.h>

#include <string>

#include "AllocationCounter.hpp"
#include "Nexum/Platform/VideoSystem.hpp"
#include "Nexum/Platform/Window.hpp"

using frame_allocations::AllocationCounter;
using frame_allocations::AllocationTally;
using nexum::platform::VideoSystem;
using nexum::platform::Window;
using nexum::platform::WindowOptions;

// The model viewer gives its title to the window at every frame (CA-15 of slice 4). SDL keeps a copy of each
// new title, so only a title that changed is given to SDL, and the same title asks for no memory. The new
// title is the control: it shows that the counter sees what SDL asks for when the title does change.
TEST_CASE("[0004-CA-15] giving a window the title it already has asks for no memory, and a new one does") {
    REQUIRE(frame_allocations::CountsSdlRequests());
    auto video = VideoSystem::Start();
    REQUIRE_MESSAGE(video.has_value(), (video ? "" : video.error().message));
    auto window = Window::Open(*video, WindowOptions{.title = "Nexum", .width = 160, .height = 120});
    REQUIRE_MESSAGE(window.has_value(), (window ? "" : window.error().message));
    REQUIRE(window->SetTitle("MuClient - test/model - key 1.25").has_value());

    AllocationTally same;
    {
        const AllocationCounter counter;
        const auto given = window->SetTitle("MuClient - test/model - key 1.25");
        same = counter.Tally();
        CHECK(given.has_value());
    }
    CHECK_MESSAGE(same.requests == 0, frame_allocations::DescribeCountedRequests());

    AllocationTally changed;
    {
        const AllocationCounter counter;
        const auto given = window->SetTitle("MuClient - test/model - key 1.50");
        changed = counter.Tally();
        CHECK(given.has_value());
    }
    CHECK(changed.requests > 0);
    CHECK(window->Title() == "MuClient - test/model - key 1.50");
}
