#pragma once

// How the texts of the authoring mode write a count with its name, one or many: "1 form", "3 forms". It is
// header-only and uses no area of the module, so every area may include it (areas.txt). Only the development
// build has texts that use it.

#include <cstddef>
#include <string>
#include <string_view>

namespace mu {

// The name that goes with `count`: `one` for 1, and `many` for any other count, 0 included. It asks for no
// memory, so a panel writes its counts with it at every frame (INV-13): ImGui::Text("%zu %s", count,
// NameOfCount(count, "forma", "formas")).
[[nodiscard]] constexpr const char* NameOfCount(std::size_t count, const char* one,
                                                const char* many) noexcept {
    return count == 1 ? one : many;
}

// The count and its name, for the messages and the log: "1 form", "3 forms".
[[nodiscard]] inline std::string Counted(std::size_t count, std::string_view one, std::string_view many) {
    return std::to_string(count) + " " + std::string(count == 1 ? one : many);
}

} // namespace mu
