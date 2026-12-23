#include "ArrangementCheck.hpp"

#include <algorithm>
#include <array>
#include <string>
#include <string_view>

namespace nexum::authoring {

namespace {

[[nodiscard]] constexpr bool IsLowercaseLetterOrDigit(char letter) noexcept {
    return (letter >= 'a' && letter <= 'z') || (letter >= '0' && letter <= '9');
}

// The rule of ToolArrangement::fileName.
[[nodiscard]] constexpr bool IsLayoutFileName(std::string_view name) noexcept {
    if (!name.ends_with(kLayoutFileNameEnding)) {
        return false;
    }
    name.remove_suffix(kLayoutFileNameEnding.size());
    return !name.empty() && IsLowercaseLetterOrDigit(name.front()) &&
           std::ranges::all_of(name,
                               [](char letter) { return letter == '-' || IsLowercaseLetterOrDigit(letter); });
}

static_assert(IsLayoutFileName(kDefaultLayoutFileName));

struct NamedShare {
    std::string_view side;
    float share;
};

} // namespace

core::Result<void> CheckArrangement(const ToolArrangement& arrangement) {
    if (!IsLayoutFileName(arrangement.fileName)) {
        return core::MakeError("the name of the file of the arrangement, \"" +
                               std::string(arrangement.fileName) +
                               "\", must be lowercase ASCII letters, digits and hyphens, starting with a "
                               "letter or a digit, and then \"" +
                               std::string(kLayoutFileNameEnding) + "\"");
    }
    const SideShares& shares = arrangement.shares;
    const std::array<NamedShare, 5> named{{
        {.side = "left side", .share = shares.left},
        {.side = "right side", .share = shares.right},
        {.side = "bottom", .share = shares.bottom},
        {.side = "lower left side", .share = shares.lowerLeft},
        {.side = "lower right side", .share = shares.lowerRight},
    }};
    for (const NamedShare& each : named) {
        // Written so that a share that is not a number is refused too.
        if (!(each.share > 0.0F && each.share < 1.0F)) {
            return core::MakeError("the share of the " + std::string(each.side) +
                                   " in the arrangement is not more than 0 and less than 1");
        }
    }
    if (!(shares.left + shares.right < 1.0F)) {
        return core::MakeError("the left and the right side of the arrangement leave nothing of the width to "
                               "the center");
    }
    return {};
}

} // namespace nexum::authoring
