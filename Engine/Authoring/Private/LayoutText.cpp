#include "LayoutText.hpp"

#include <optional>
#include <string>

#include "Nexum/Core/Utf8.hpp"

namespace nexum::authoring {

namespace {

constexpr char kLineFeed = '\n';
constexpr char kCarriageReturn = '\r';

[[nodiscard]] std::string Quoted(std::string_view text) {
    return "\"" + std::string(text) + "\"";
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

// The text before its last line, when that line is `line`, alone on its line, with or without the end of a
// line after it.
[[nodiscard]] std::optional<std::string_view> BeforeLastLine(std::string_view text, std::string_view line) {
    if (text.ends_with(kLineFeed)) {
        text.remove_suffix(1);
    }
    if (text.ends_with(kCarriageReturn)) {
        text.remove_suffix(1);
    }
    if (!text.ends_with(line)) {
        return std::nullopt;
    }
    text.remove_suffix(line.size());
    if (!text.empty() && !text.ends_with(kLineFeed)) {
        return std::nullopt;
    }
    return text;
}

} // namespace

std::string LayoutOf(std::string_view settings) {
    std::string layout;
    layout.reserve(kLayoutFirstLine.size() + settings.size() + kLayoutLastLine.size() + 3);
    layout += kLayoutFirstLine;
    layout += kLineFeed;
    layout += settings;
    if (!settings.empty() && !settings.ends_with(kLineFeed)) {
        layout += kLineFeed;
    }
    layout += kLayoutLastLine;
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
    const std::optional<std::string_view> settings = BeforeLastLine(*rest, kLayoutLastLine);
    if (!settings) {
        return core::MakeError("the arrangement is cut: it does not end with the line " +
                               Quoted(kLayoutLastLine));
    }
    return *settings;
}

} // namespace nexum::authoring
