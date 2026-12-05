#include "MuImport/Convert/NameEscaping.hpp"

#include <cstddef>

namespace muimport::convert {

namespace {

constexpr char kEscape = '%';
constexpr unsigned char kFirstPrintable = 0x20;
constexpr unsigned char kLastPrintable = 0x7E;
constexpr std::string_view kDigits = "0123456789ABCDEF";
constexpr std::size_t kDigitBase = 16;

[[nodiscard]] bool KeepsAsItIs(unsigned char byte) noexcept {
    return byte >= kFirstPrintable && byte <= kLastPrintable && byte != static_cast<unsigned char>(kEscape);
}

} // namespace

std::string EscapeName(std::string_view name) {
    std::string text;
    text.reserve(name.size());
    for (const char letter : name) {
        const auto byte = static_cast<unsigned char>(letter);
        if (KeepsAsItIs(byte)) {
            text += letter;
            continue;
        }
        const std::size_t value = byte;
        text += kEscape;
        text += kDigits[value / kDigitBase];
        text += kDigits[value % kDigitBase];
    }
    return text;
}

} // namespace muimport::convert
