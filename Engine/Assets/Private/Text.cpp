#include "Text.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <span>

namespace nexum::assets {

namespace {

// RFC 3629, section 4: the first byte of a character of 2 to 4 bytes, and the range of its second byte, which
// keeps out the longer forms of a shorter character, the surrogates and what is past U+10FFFF. Every other
// byte after the first is from 80 to BF. The lowest lead of two bytes is in binary, an exception of the
// terms check: its hexadecimal form is a term of the red line (INV-03, P-0031).
struct Utf8Lead {
    std::uint8_t first;
    std::uint8_t last;
    std::size_t length;
    std::uint8_t lowestSecond;
    std::uint8_t highestSecond;
};

constexpr std::array kUtf8Leads{
    Utf8Lead{0b1100'0010, 0xDF, 2, 0x80, 0xBF}, Utf8Lead{0xE0, 0xE0, 3, 0xA0, 0xBF},
    Utf8Lead{0xE1, 0xEC, 3, 0x80, 0xBF},        Utf8Lead{0xED, 0xED, 3, 0x80, 0x9F},
    Utf8Lead{0xEE, 0xEF, 3, 0x80, 0xBF},        Utf8Lead{0xF0, 0xF0, 4, 0x90, 0xBF},
    Utf8Lead{0xF1, 0xF3, 4, 0x80, 0xBF},        Utf8Lead{0xF4, 0xF4, 4, 0x80, 0x8F},
};
constexpr std::uint8_t kLowestNext = 0x80;
constexpr std::uint8_t kHighestNext = 0xBF;
// The control characters: C0 (00 to 1F) and DEL (7F), of one byte, and C1 (U+0080 to U+009F), C2 80 to C2 9F.
constexpr std::uint8_t kFirstShown = 0x20;
constexpr std::uint8_t kDelete = 0x7F;
constexpr std::uint8_t kC1Lead = 0b1100'0010;
constexpr std::uint8_t kLastC1Second = 0x9F;

// Where a text stops being UTF-8 without control characters, and why.
struct TextFault {
    std::size_t at = 0;
    bool control = false;
};

// The character that starts at a byte of the text: its length, or the fault that stops the text there.
struct Character {
    std::size_t length = 0;
    std::optional<TextFault> fault;
};

[[nodiscard]] std::uint8_t UnitAt(std::string_view text, std::size_t at) noexcept {
    return static_cast<std::uint8_t>(text[at]);
}

[[nodiscard]] bool IsNext(char unit) noexcept {
    const auto value = static_cast<std::uint8_t>(unit);
    return value >= kLowestNext && value <= kHighestNext;
}

[[nodiscard]] const Utf8Lead* FindLead(std::uint8_t first) noexcept {
    const auto found = std::ranges::find_if(
        kUtf8Leads, [first](const Utf8Lead& one) { return first >= one.first && first <= one.last; });
    return found == kUtf8Leads.end() ? nullptr : &*found;
}

[[nodiscard]] Character CharacterAt(std::string_view text, std::size_t at) noexcept {
    const std::uint8_t first = UnitAt(text, at);
    const Character control{.length = 0, .fault = TextFault{.at = at, .control = true}};
    const Character notUtf8{.length = 0, .fault = TextFault{.at = at, .control = false}};
    if (first < kFirstShown || first == kDelete) {
        return control;
    }
    if (first < kDelete) {
        return Character{.length = 1, .fault = std::nullopt};
    }
    const Utf8Lead* lead = FindLead(first);
    if (lead == nullptr || lead->length > text.size() - at) {
        return notUtf8;
    }
    const std::uint8_t second = UnitAt(text, at + 1);
    if (second < lead->lowestSecond || second > lead->highestSecond ||
        !std::ranges::all_of(text.substr(at + 2, lead->length - 2), IsNext)) {
        return notUtf8;
    }
    if (first == kC1Lead && second <= kLastC1Second) {
        return control;
    }
    return Character{.length = lead->length, .fault = std::nullopt};
}

[[nodiscard]] std::optional<TextFault> FaultOf(std::string_view text) noexcept {
    for (std::size_t at = 0; at < text.size();) {
        const Character character = CharacterAt(text, at);
        if (character.fault) {
            return character.fault;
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
