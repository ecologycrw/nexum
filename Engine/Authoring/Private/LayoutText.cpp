#include "LayoutText.hpp"

#include <algorithm>
#include <optional>
#include <span>
#include <string>

#include "Nexum/Core/Sha256.hpp"
#include "Nexum/Core/Utf8.hpp"

namespace nexum::authoring {

namespace {

constexpr char kLineFeed = '\n';
constexpr char kCarriageReturn = '\r';
constexpr std::string_view kWindowsLineEnd = "\r\n";

[[nodiscard]] std::string Quoted(std::string_view text) {
    return "\"" + std::string(text) + "\"";
}

void AddText(core::Sha256& sum, std::string_view text) noexcept {
    sum.Add(std::as_bytes(std::span(text.data(), text.size())));
}

// Takes away the end of a line at the start of `text`: a line feed, with or without a carriage return before
// it. False when there is none.
[[nodiscard]] bool TakeLineEndAtStart(std::string_view& text) noexcept {
    if (text.starts_with(kCarriageReturn)) {
        text.remove_prefix(1);
    }
    if (!text.starts_with(kLineFeed)) {
        return false;
    }
    text.remove_prefix(1);
    return true;
}

// The text after its first line, when that line is `line`.
[[nodiscard]] std::optional<std::string_view> AfterFirstLine(std::string_view text, std::string_view line) {
    if (!text.starts_with(line)) {
        return std::nullopt;
    }
    text.remove_prefix(line.size());
    if (!TakeLineEndAtStart(text)) {
        return std::nullopt;
    }
    return text;
}

// The text before its last line and that line, without the end of a line after it.
struct LastLine {
    std::string_view before;
    std::string_view line;
};

[[nodiscard]] LastLine SplitLastLine(std::string_view text) noexcept {
    if (text.ends_with(kLineFeed)) {
        text.remove_suffix(1);
    }
    if (text.ends_with(kCarriageReturn)) {
        text.remove_suffix(1);
    }
    const std::size_t lineFeed = text.rfind(kLineFeed);
    if (lineFeed == std::string_view::npos) {
        return LastLine{.before = {}, .line = text};
    }
    return LastLine{.before = text.substr(0, lineFeed + 1), .line = text.substr(lineFeed + 1)};
}

// The sum that a last line writes, when it is the last line of an arrangement.
[[nodiscard]] std::optional<std::string_view> SumInLastLine(std::string_view line) noexcept {
    if (!line.starts_with(kLayoutLastLineStart)) {
        return std::nullopt;
    }
    line.remove_prefix(kLayoutLastLineStart.size());
    const bool digits = std::ranges::all_of(line, [](char letter) {
        return (letter >= '0' && letter <= '9') || (letter >= 'a' && letter <= 'f');
    });
    if (line.size() != kLayoutSumDigits || !digits) {
        return std::nullopt;
    }
    return line;
}

} // namespace

std::string LayoutSumOf(std::string_view settings) {
    core::Sha256 sum;
    std::size_t from = 0;
    for (std::size_t at = settings.find(kWindowsLineEnd); at != std::string_view::npos;
         at = settings.find(kWindowsLineEnd, at + kWindowsLineEnd.size())) {
        AddText(sum, settings.substr(from, at - from));
        // The line feed is the start of the next part.
        from = at + 1;
    }
    AddText(sum, settings.substr(from));
    return core::ToString(sum.Value());
}

std::string LayoutOf(std::string_view settings) {
    std::string layout;
    layout.reserve(kLayoutFirstLine.size() + settings.size() + kLayoutLastLineStart.size() +
                   kLayoutSumDigits + 3);
    layout += kLayoutFirstLine;
    layout += kLineFeed;
    layout += settings;
    if (!settings.empty() && !settings.ends_with(kLineFeed)) {
        layout += kLineFeed;
    }
    const std::string_view kept = std::string_view(layout).substr(kLayoutFirstLine.size() + 1);
    const std::string sum = LayoutSumOf(kept);
    layout += kLayoutLastLineStart;
    layout += sum;
    layout += kLineFeed;
    return layout;
}

core::Result<std::string_view> SettingsOf(std::string_view layout) {
    if (layout.size() > kLayoutLimit) {
        return core::MakeError("the arrangement has " + std::to_string(layout.size()) +
                               " bytes, more than the limit of " + std::to_string(kLayoutLimit));
    }
    if (const std::optional<std::size_t> fault = core::FindNotUtf8(layout)) {
        return core::MakeError("the arrangement is not UTF-8 at its byte " + std::to_string(*fault));
    }
    const std::optional<std::string_view> rest = AfterFirstLine(layout, kLayoutFirstLine);
    if (!rest) {
        return core::MakeError("the arrangement does not start with the line " + Quoted(kLayoutFirstLine));
    }
    const LastLine last = SplitLastLine(*rest);
    const std::optional<std::string_view> written = SumInLastLine(last.line);
    if (!written) {
        return core::MakeError("the arrangement is cut: it does not end with the line " +
                               Quoted(kLayoutLastLineStart) + " and the " + std::to_string(kLayoutSumDigits) +
                               " lowercase hexadecimal digits of its sum");
    }
    if (const std::string sum = LayoutSumOf(last.before); sum != *written) {
        return core::MakeError(
            "the arrangement was changed after the shell wrote it: its settings have the sum " + sum +
            ", and its last line says " + std::string(*written));
    }
    return last.before;
}

} // namespace nexum::authoring
