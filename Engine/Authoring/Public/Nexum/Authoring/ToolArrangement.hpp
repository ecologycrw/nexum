#pragma once

#include <string_view>

namespace nexum::authoring {

// The file of the arrangement of a shell whose tool gives no other name (ToolShell::ReadLayout).
inline constexpr std::string_view kDefaultLayoutFileName = "authoring-layout.ini";

// The ending of the name of every file of an arrangement, after the part that is the name of the tool.
inline constexpr std::string_view kLayoutFileNameEnding = "-layout.ini";

// How the default arrangement cuts the background of the shell among the sides that have panels (PanelSide),
// which it cuts in this order: the left, the right and the bottom, and then the lower part of the left and of
// the right. Each share is more than 0 and less than 1, and the left and the right side leave some of the
// width to the center.
struct SideShares {
    // The width of the left side, as a share of the width of the background. The titles of three tabs fit in
    // the default one from a width of 960 pixels on (CA-13 of slice 6).
    float left = 0.32F;
    // The width of the right side, as a share of the width of the background. Without panels on the left, the
    // right side and the center share the width of the left one too, in the same proportion between them.
    float right = 0.2F;
    // The height of the bottom, as a share of the height of the whole target: the first frame, which cuts it,
    // does not know the height of the menu yet, and only the center gives its place to the menu afterwards.
    float bottom = 1.0F / 3.0F;
    // The height of the lower left side, as a share of the height of the left side.
    float lowerLeft = 0.4F;
    // The height of the lower right side, as a share of the height of the right side.
    float lowerRight = 0.4F;
};

// What each tool chooses for its own arrangement (ToolShell::Create), so that a tool neither opens in the
// proportions of another nor changes the arrangement that another one keeps (P-0054).
struct ToolArrangement {
    // The name of the file where the arrangement is kept, without a folder: lowercase ASCII letters, digits
    // and hyphens, starting with a letter or a digit, and then kLayoutFileNameEnding, such as
    // "example-layout.ini". Two names of this rule are two files on every system, also where the case of the
    // letters does not count, and none is a path, a device of Windows or the new file next to another one
    // (platform::ReplaceFileBytes). Tools that keep their arrangements in the same folder give different
    // names. Keep it the same from one version of the program to the next, so the arrangement is still found.
    std::string_view fileName = kDefaultLayoutFileName;
    SideShares shares;
};

} // namespace nexum::authoring
