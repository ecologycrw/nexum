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
inline constexpr std::string_view kLayoutFirstLine = "; Nexum authoring layout, version 1";
// The last line: a text without it was cut.
inline constexpr std::string_view kLayoutLastLine = "; end of the Nexum authoring layout";
// The largest arrangement the shell reads, in bytes: 1 MiB.
inline constexpr std::size_t kLayoutLimit = std::size_t{1024} * 1024;

// The whole arrangement: the first line, the text of the settings of ImGui and the last line, each line ended
// by a line feed.
[[nodiscard]] std::string LayoutOf(std::string_view settings);

// The text of the settings of ImGui inside an arrangement, between its first and its last line. A line may
// end with a carriage return and a line feed, as a text editor of Windows writes it. Returns an error with
// the reason for an arrangement larger than kLayoutLimit, one that is not UTF-8, one without the first line
// of this version and one without the last line.
[[nodiscard]] core::Result<std::string_view> SettingsOf(std::string_view layout);

} // namespace nexum::authoring
