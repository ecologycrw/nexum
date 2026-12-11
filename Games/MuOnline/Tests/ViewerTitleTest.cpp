// The title of the window of the model viewer (CA-15 of slice 4): the model, the clip, the key and the speed.
#include <doctest/doctest.h>

#include <string>
#include <string_view>

#include "Mu/Viewer/ViewerTitle.hpp"

using mu::viewer::ViewerStatus;
using mu::viewer::ViewerTitle;
using nexum::animation::ClipEnd;

namespace {

[[nodiscard]] ViewerStatus Playing() {
    return ViewerStatus{.model = "monster/monster01",
                        .loading = false,
                        .drawable = true,
                        .clip = 2,
                        .clipCount = 7,
                        .keyCount = 12,
                        .frame = 4.25F,
                        .speed = 0.25F,
                        .end = ClipEnd::Repeat,
                        .paused = false,
                        .lightOn = true};
}

} // namespace

TEST_CASE("[0004-CA-15] the title shows the model, the clip, the key, the speed and the end") {
    ViewerTitle title;
    CHECK(title.Format(Playing()) == "MuClient - monster/monster01 - clip 3 of 7 (12 keys) - key 4.25 - "
                                     "0.25 keys per tick (not the game's) - Repeat");

    ViewerStatus status = Playing();
    status.keyCount = 1;
    status.frame = 0.0F;
    status.speed = 5.0F;
    status.end = ClipEnd::StopAtEnd;
    status.paused = true;
    status.lightOn = false;
    CHECK(title.Format(status) == "MuClient - monster/monster01 - clip 3 of 7 (1 key) - key 0.00 - 5.00 keys "
                                  "per tick (not the game's) - Stop at the end - paused - light off");

    // The two digits are rounded.
    status = Playing();
    status.frame = 9.999F;
    status.speed = 0.049999F;
    CHECK(title.Format(status) == "MuClient - monster/monster01 - clip 3 of 7 (12 keys) - key 10.00 - "
                                  "0.05 keys per tick (not the game's) - Repeat");
}

TEST_CASE(
    "[0004-CA-15] the title says when the model loads, and when a clip or the whole model has no keys") {
    ViewerTitle title;
    ViewerStatus status = Playing();
    status.loading = true;
    CHECK(title.Format(status) == "MuClient - monster/monster01 - loading");

    status = Playing();
    status.keyCount = 0;
    CHECK(title.Format(status) ==
          "MuClient - monster/monster01 - clip 3 of 7 (0 keys: the original would close "
          "when drawing it) - 0.25 keys per tick (not the game's) - Repeat");

    status = Playing();
    status.drawable = false;
    CHECK(title.Format(status) == "MuClient - monster/monster01 - no clip has keys: the model is not drawn");
}

TEST_CASE("the title cuts a name too long for it") {
    ViewerTitle title;
    const std::string longName(1000, 'a');
    ViewerStatus status = Playing();
    status.model = longName;
    const std::string_view text = title.Format(status);
    CHECK(text.size() == 512);
    CHECK(text.starts_with("MuClient - aaa"));
}
