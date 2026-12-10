// The skeleton of a model: the track of each bone and the order in which a pose places the bones.
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include <doctest/doctest.h>

#include "Nexum/Animation/Skeleton.hpp"
#include "Nexum/Assets/Model.hpp"
#include "TestModels.hpp"

namespace {

using nexum::animation::Skeleton;
using nexum::animation::SkeletonBone;
using nexum::animation::tests::Bone;
using nexum::assets::ModelBone;

[[nodiscard]] std::vector<std::uint16_t> OrderOf(const Skeleton& skeleton) {
    const auto order = skeleton.PlacingOrder();
    return {order.begin(), order.end()};
}

} // namespace

TEST_CASE("each bone that is not empty takes the next track, in the order of the bones") {
    const std::vector<ModelBone> bones = {Bone(-1, false), Bone(-1, true), Bone(0, false), Bone(-1, true),
                                          Bone(2, false)};
    const Skeleton skeleton(bones);

    CHECK(skeleton.TrackCount() == 3);
    const auto placed = skeleton.Bones();
    REQUIRE(placed.size() == 5);
    CHECK(placed[0] == SkeletonBone{-1, std::uint16_t{0}});
    CHECK(placed[1] == SkeletonBone{-1, std::nullopt});
    CHECK(placed[2] == SkeletonBone{0, std::uint16_t{1}});
    CHECK(placed[3] == SkeletonBone{-1, std::nullopt});
    CHECK(placed[4] == SkeletonBone{2, std::uint16_t{2}});
}

TEST_CASE(
    "the bones are placed in their order, and a parent that comes after its child moves to just before it") {
    SUBCASE("each parent before its children keeps the order of the bones") {
        const std::vector<ModelBone> bones = {Bone(-1, false), Bone(0, false), Bone(-1, true),
                                              Bone(1, false)};
        CHECK(OrderOf(Skeleton(bones)) == std::vector<std::uint16_t>{0, 1, 2, 3});
    }
    SUBCASE("bone 1 waits for bone 3, which waits for bone 4") {
        const std::vector<ModelBone> bones = {Bone(-1, false), Bone(3, false), Bone(0, false), Bone(4, false),
                                              Bone(-1, false)};
        CHECK(OrderOf(Skeleton(bones)) == std::vector<std::uint16_t>{0, 4, 3, 1, 2});
    }
    SUBCASE("a chain of the most bones, each the child of the next one, is placed from its end") {
        std::vector<ModelBone> bones(nexum::assets::kMostModelBones);
        for (std::size_t bone = 0; bone + 1 < bones.size(); ++bone) {
            bones[bone] = Bone(static_cast<std::int16_t>(bone + 1), false);
        }
        std::vector<std::uint16_t> expected;
        for (std::size_t bone = bones.size(); bone > 0; --bone) {
            expected.push_back(static_cast<std::uint16_t>(bone - 1));
        }
        const Skeleton skeleton(bones);
        CHECK(OrderOf(skeleton) == expected);
        CHECK(skeleton.TrackCount() == nexum::assets::kMostModelBones);
    }
}

TEST_CASE("a model without bones has an empty skeleton") {
    const Skeleton skeleton(std::vector<ModelBone>{});
    CHECK(skeleton.Bones().empty());
    CHECK(skeleton.PlacingOrder().empty());
    CHECK(skeleton.TrackCount() == 0);
}
