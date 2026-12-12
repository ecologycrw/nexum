#include "Text.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <span>

#include "Nexum/Core/Utf8.hpp"

namespace nexum::assets {

namespace {

// The control characters: C0 (U+0000 to U+001F), DEL (U+007F) and C1 (U+0080 to U+009F).
constexpr char32_t kFirstShown = 0x20;
constexpr char32_t kDelete = 0x7F;
constexpr char32_t kFirstC1 = 0x80;
constexpr char32_t kLastC1 = 0x9F;

// Where a text stops being UTF-8 without control characters, and why.
struct TextFault {
    std::size_t at = 0;
    bool control = false;
};

[[nodiscard]] constexpr bool IsControl(char32_t number) noexcept {
    return number < kFirstShown || number == kDelete || (number >= kFirstC1 && number <= kLastC1);
}

[[nodiscard]] std::optional<TextFault> FaultOf(std::string_view text) noexcept {
    for (std::size_t at = 0; at < text.size();) {
        const core::Utf8Character character = core::Utf8CharacterAt(text, at);
        if (character.length == 0) {
            return TextFault{.at = at, .control = false};
        }
        if (IsControl(character.number)) {
            return TextFault{.at = at, .control = true};
        }
        at += character.length;
    }
    return std::nullopt;
}

// The size, in a field of `Size`, and the bytes.
template <typename Size>
[[nodiscard]] core::Result<std::string> ReadText(core::ByteReader& reader, std::string_view what) {
    const auto size = reader.Read<Size>(what);
    if (!size) {
        return tl::unexpected(size.error());
    }
    const auto bytes = reader.ReadBytes(*size, what);
    if (!bytes) {
        return tl::unexpected(bytes.error());
    }
    std::string text(bytes->size(), '\0');
    std::ranges::transform(*bytes, text.begin(), [](std::byte unit) { return static_cast<char>(unit); });
    return text;
}

template <typename Size>
void WriteText(core::ByteWriter& writer, std::string_view text) {
    writer.Write(static_cast<Size>(text.size()));
    writer.WriteBytes(std::as_bytes(std::span(text)));
}

} // namespace

core::Result<void> CheckText(std::string_view text, std::size_t longest, std::string_view what) {
    if (text.size() > longest) {
        return core::MakeError(std::string(what) + " has " + std::to_string(text.size()) +
                               " bytes, more than " + std::to_string(longest));
    }
    const auto fault = FaultOf(text);
    if (!fault) {
        return {};
    }
    return core::MakeError(std::string(what) +
                           (fault->control ? " has a control character" : " is not UTF-8") + " at its byte " +
                           std::to_string(fault->at));
}

core::Result<std::string> ReadShortText(core::ByteReader& reader, std::string_view what) {
    return ReadText<std::uint8_t>(reader, what);
}

core::Result<std::string> ReadLongText(core::ByteReader& reader, std::string_view what) {
    return ReadText<std::uint16_t>(reader, what);
}

void WriteShortText(core::ByteWriter& writer, std::string_view text) {
    WriteText<std::uint8_t>(writer, text);
}

void WriteLongText(core::ByteWriter& writer, std::string_view text) {
    WriteText<std::uint16_t>(writer, text);
}

} // namespace nexum::assets
