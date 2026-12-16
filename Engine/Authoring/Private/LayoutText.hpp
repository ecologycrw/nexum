#pragma once

#include <cstddef>
#include <string>
#include <string_view>

#include "Nexum/Core/Result.hpp"

namespace nexum::authoring {

// The arrangement the shell keeps (CA-08 of slice 5) is the text of the settings of ImGui between two lines
// of the shell. ImGui reads a line that starts with ";" as a comment, so the two lines are comments for it.
//
// The first line names the text and its version: a text of another version is not read.
inline constexpr std::string_view kLayoutFirstLine = "; Nexum authoring layout, version 2";
// The last line: this start, then the SHA-256 of the settings between the two lines, as 64 lowercase
// hexadecimal digits. A text without it was cut, and a text whose settings have another sum was changed after
// the shell wrote it. ImGui reads only settings that it wrote itself: its reader trusts them, and a docking
// it did not write may stop the program (the review of slice 5).
inline constexpr std::string_view kLayoutLastLineStart = "; end of the Nexum authoring layout, sha256 ";
// The number of hexadecimal digits of the sum in the last line.
inline constexpr std::size_t kLayoutSumDigits = 64;
// The largest arrangement the shell reads, in bytes: 1 MiB.
inline constexpr std::size_t kLayoutLimit = std::size_t{1024} * 1024;

// The sum of the settings of an arrangement, as the last line writes it: the SHA-256 of the text, with each
// carriage return before a line feed left out, so the lines of a text editor of Windows have the same sum.
[[nodiscard]] std::string LayoutSumOf(std::string_view settings);

// The whole arrangement: the first line, the text of the settings of ImGui and the last line with their sum,
// each line ended by a line feed.
[[nodiscard]] std::string LayoutOf(std::string_view settings);

// The text of the settings of ImGui inside an arrangement, between its first and its last line. A line may
// end with a carriage return and a line feed, as a text editor of Windows writes it. Returns an error with
// the reason for an arrangement larger than kLayoutLimit, one that is not UTF-8, one without the first line
// of this version, one without the last line and one whose settings do not have the sum of the last line.
[[nodiscard]] core::Result<std::string_view> SettingsOf(std::string_view layout);

} // namespace nexum::authoring
