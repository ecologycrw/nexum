#include "VisualProof/ProofOptions.hpp"

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

namespace visualproof {

namespace core = nexum::core;

namespace {

constexpr std::string_view kTolerance = "--tolerance";
constexpr std::string_view kPixelsBeyond = "--pixels-beyond";

// The whole number that is all of the text, when it fits in Number: no sign, no spaces, no other characters.
template <typename Number>
[[nodiscard]] std::optional<Number> ParseWhole(std::string_view text) {
    Number value{};
    if (text.empty()) {
        return std::nullopt;
    }
    // from_chars reads between two pointers, so the text needs no null at its end.
    const char* const first = std::to_address(text.begin());
    const char* const last = std::to_address(text.end());
    const auto [end, error] = std::from_chars(first, last, value);
    if (error != std::errc{} || end != last) {
        return std::nullopt;
    }
    return value;
}

// What the command line gave, before it is checked to be complete.
struct GivenArguments {
    std::vector<std::string_view> images;
    std::optional<std::uint8_t> levels;
    std::optional<std::uint32_t> pixelsBeyond;
};

// Reads the value of an option that comes once, a whole number from 0 to the largest Number.
template <typename Number>
[[nodiscard]] core::Result<void> ReadCount(std::span<const std::string_view> given, std::size_t& index,
                                           std::optional<Number>& value) {
    const std::string_view option = given[index];
    if (value) {
        return core::MakeError(std::string(option) + " was given twice");
    }
    if (index + 1 == given.size()) {
        return core::MakeError(std::string(option) + " needs a value");
    }
    ++index;
    value = ParseWhole<Number>(given[index]);
    if (!value) {
        return core::MakeError(std::string(option) + " needs a whole number from 0 to " +
                               std::to_string(std::numeric_limits<Number>::max()) + ", not '" +
                               std::string(given[index]) + "'");
    }
    return {};
}

[[nodiscard]] core::Result<GivenArguments> ReadArguments(std::span<const std::string_view> given) {
    GivenArguments read;
    for (std::size_t index = 0; index < given.size(); ++index) {
        const std::string_view argument = given[index];
        if (argument == kTolerance) {
            if (auto levels = ReadCount(given, index, read.levels); !levels) {
                return tl::unexpected(levels.error());
            }
        } else if (argument == kPixelsBeyond) {
            if (auto pixels = ReadCount(given, index, read.pixelsBeyond); !pixels) {
                return tl::unexpected(pixels.error());
            }
        } else if (argument.starts_with("-")) {
            return core::MakeError("unknown option '" + std::string(argument) + "'");
        } else if (read.images.size() == 2) {
            return core::MakeError("unexpected argument '" + std::string(argument) + "'");
        } else {
            read.images.push_back(argument);
        }
    }
    return read;
}

} // namespace

core::Result<ProofOptions> ParseProofOptions(std::span<const std::string_view> arguments) {
    const std::span<const std::string_view> given = arguments.empty() ? arguments : arguments.subspan(1);
    auto read = ReadArguments(given);
    if (!read) {
        return tl::unexpected(read.error());
    }
    if (read->images.size() != 2) {
        return core::MakeError("visualproof needs the capture and the approved image");
    }
    if (!read->levels) {
        return core::MakeError(
            "--tolerance is missing: each scene states its own tolerance (docs/VISUAL.md)");
    }
    return ProofOptions{
        .capture = std::filesystem::path(std::string(read->images[0])),
        .approved = std::filesystem::path(std::string(read->images[1])),
        .tolerance = Tolerance{.levels = *read->levels, .pixelsBeyond = read->pixelsBeyond.value_or(0)}};
}

} // namespace visualproof
