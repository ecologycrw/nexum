#pragma once

// How the texts of the module write a count with its name, one or many: "1 form", "3 forms". The lines of the
// log, the reasons and the panels of the authoring tools share it. It is header-only and uses no area of the
// module, so every area may include it (areas.txt).

#include <cstdint>
#include <string>

#include "Nexum/Debug/LogLine.hpp"

namespace mu {

// The name that goes with `count`: `one` for 1, and `many` for any other count, 0 included. It asks for no
// memory, so a panel writes its counts with it at every frame (INV-13): ImGui::Text("%zu %s", count,
// NameOfCount(count, "forma", "formas")).
[[nodiscard]] constexpr const char* NameOfCount(std::uint64_t count, const char* one,
                                                const char* many) noexcept {
    return count == 1 ? one : many;
}

// The count and its name, for the messages and the log: "1 form", "3 forms".
[[nodiscard]] inline std::string Counted(std::uint64_t count, const char* one, const char* many) {
    return std::to_string(count) + " " + NameOfCount(count, one, many);
}

// The same text at the end of a line built in place, and the line back. It asks for no memory, for the code
// of the hot path that says what it did (INV-13).
inline nexum::debug::LogLine& AppendCounted(nexum::debug::LogLine& line, std::uint64_t count, const char* one,
                                            const char* many) noexcept {
    return line.AppendNumber(count).Append(" ").Append(NameOfCount(count, one, many));
}

} // namespace mu
