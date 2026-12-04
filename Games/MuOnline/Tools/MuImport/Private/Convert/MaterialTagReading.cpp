#include "MuImport/Convert/MaterialTagReading.hpp"

#include <array>
#include <cstddef>

#include "Mu/Assets/MaterialTags.hpp"

namespace muimport::convert {

namespace {

namespace tags = mu::assets;

// The numbers of the rule (docs/specs/formatos/texturas-ozj-ozt.md, "Texture Script" and "Achar o
// arquivo", of the knowledge center).
constexpr char kLettersStart = '_';
constexpr char kLettersEnd = '.';
constexpr std::size_t kMostLetters = 4;
constexpr std::string_view kGlowingName = "mu_rgb_lights.jpg";
constexpr std::string_view kHiddenPrefix = "hid";

struct LetterCode {
    std::string_view letters;
    std::uint32_t tag = 0;
};

// No code starts another, so the order does not matter.
constexpr std::array<LetterCode, 6> kLetterCodes{{
    {.letters = "R", .tag = tags::kMaterialMayGlow},
    {.letters = "H", .tag = tags::kMaterialHiddenInSomeDrawings},
    {.letters = "S", .tag = tags::kMaterialMovingTexture},
    {.letters = "N", .tag = tags::kMaterialNoReflections},
    {.letters = "DC", .tag = tags::kMaterialBlackCopy},
    {.letters = "DT", .tag = tags::kMaterialTexturedCopy},
}};

// The characters that carry the codes, which may be none.
[[nodiscard]] std::string_view LettersOf(std::string_view name) noexcept {
    const std::size_t start = name.find(kLettersStart);
    if (start == std::string_view::npos) {
        return {};
    }
    const std::string_view letters = name.substr(start + 1, kMostLetters);
    return letters.substr(0, letters.find(kLettersEnd));
}

// The code at the start of the letters, or none when they start with anything else.
[[nodiscard]] const LetterCode* CodeAt(std::string_view letters) noexcept {
    for (const LetterCode& code : kLetterCodes) {
        if (letters.starts_with(code.letters)) {
            return &code;
        }
    }
    return nullptr;
}

// One wrong character cancels every mark of the letters.
[[nodiscard]] std::uint32_t ReadLetters(std::string_view letters) noexcept {
    std::uint32_t found = 0;
    while (!letters.empty()) {
        const LetterCode* code = CodeAt(letters);
        if (code == nullptr) {
            return 0;
        }
        found |= code->tag;
        letters.remove_prefix(code->letters.size());
    }
    return found;
}

} // namespace

std::uint32_t ReadMaterialTags(std::string_view textureName) noexcept {
    std::uint32_t found = ReadLetters(LettersOf(textureName));
    if (textureName == kGlowingName) {
        found |= tags::kMaterialMayGlow;
    }
    if (textureName.starts_with(kHiddenPrefix)) {
        found |= tags::kMaterialHiddenMesh;
    }
    return found;
}

} // namespace muimport::convert
