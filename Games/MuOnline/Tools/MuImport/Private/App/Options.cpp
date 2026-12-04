#include "MuImport/App/Options.hpp"

#include <cstddef>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace muimport::app {

namespace core = nexum::core;

namespace {

constexpr std::string_view kCheck = "check";
constexpr std::string_view kData = "--data";

// The value of the option at `index`, which moves to it. Refuses an option given twice or without a value.
[[nodiscard]] core::Result<std::string_view> ReadValue(std::span<const std::string_view> given,
                                                       std::size_t& index,
                                                       const std::optional<std::string_view>& before) {
    const std::string_view option = given[index];
    if (before) {
        return core::MakeError(std::string(option) + " was given twice");
    }
    if (index + 1 == given.size()) {
        return core::MakeError(std::string(option) + " needs a value");
    }
    ++index;
    return given[index];
}

} // namespace

core::Result<Options> ParseOptions(std::span<const std::string_view> arguments) {
    if (arguments.size() < 2) {
        return core::MakeError("muimport needs a command");
    }
    if (arguments[1] != kCheck) {
        return core::MakeError("unknown command '" + std::string(arguments[1]) + "'");
    }

    const std::span<const std::string_view> given = arguments.subspan(2);
    std::optional<std::string_view> data;
    for (std::size_t index = 0; index < given.size(); ++index) {
        const std::string_view argument = given[index];
        if (argument != kData) {
            return core::MakeError(argument.starts_with("-")
                                       ? "unknown option '" + std::string(argument) + "'"
                                       : "unexpected argument '" + std::string(argument) + "'");
        }
        auto value = ReadValue(given, index, data);
        if (!value) {
            return tl::unexpected(value.error());
        }
        data = *value;
    }
    if (!data) {
        return core::MakeError("--data is missing: check needs the folder of the installation");
    }
    if (data->empty()) {
        return core::MakeError("--data needs a folder, not an empty text");
    }
    return Options{.command = Command::Check, .data = std::filesystem::path(std::string(*data))};
}

} // namespace muimport::app
