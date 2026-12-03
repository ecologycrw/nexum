#pragma once

#include <filesystem>
#include <string>

namespace nexum::test_support {

// A path as the engine writes it in its messages: in UTF-8, on every system. A test builds the exact text of
// a refusal that names a file with it (docs/CONVENTIONS.md, "Testes").
[[nodiscard]] inline std::string Utf8(const std::filesystem::path& path) {
    std::string text;
    for (const char8_t unit : path.u8string()) {
        text.push_back(static_cast<char>(unit));
    }
    return text;
}

} // namespace nexum::test_support
