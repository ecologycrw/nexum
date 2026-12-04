#include "MuImport/App/Options.hpp"

#include <cstddef>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace muimport::app {

namespace core = nexum::core;

namespace {

constexpr std::string_view kCheck = "check";
constexpr std::string_view kImport = "import";
constexpr std::string_view kData = "--data";
constexpr std::string_view kCache = "--cache";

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

// A folder given by an option: refused when it is missing or empty.
[[nodiscard]] core::Result<std::filesystem::path> FolderOf(const std::optional<std::string_view>& value,
                                                           std::string_view option, std::string_view command,
                                                           std::string_view what) {
    if (!value) {
        return core::MakeError(std::string(option) + " is missing: " + std::string(command) + " needs " +
                               std::string(what));
    }
    if (value->empty()) {
        return core::MakeError(std::string(option) + " needs a folder, not an empty text");
    }
    return std::filesystem::path(std::string(*value));
}

} // namespace

core::Result<Options> ParseOptions(std::span<const std::string_view> arguments) {
    if (arguments.size() < 2) {
        return core::MakeError("muimport needs a command");
    }
    const std::string_view command = arguments[1];
    if (command != kCheck && command != kImport) {
        return core::MakeError("unknown command '" + std::string(command) + "'");
    }

    const std::span<const std::string_view> given = arguments.subspan(2);
    std::optional<std::string_view> data;
    std::optional<std::string_view> cache;
    for (std::size_t index = 0; index < given.size(); ++index) {
        const std::string_view argument = given[index];
        const bool isData = argument == kData;
        if (!isData && (argument != kCache || command != kImport)) {
            return core::MakeError(argument.starts_with("-")
                                       ? "unknown option '" + std::string(argument) + "' for " +
                                             std::string(command)
                                       : "unexpected argument '" + std::string(argument) + "'");
        }
        std::optional<std::string_view>& option = isData ? data : cache;
        auto value = ReadValue(given, index, option);
        if (!value) {
            return tl::unexpected(value.error());
        }
        option = *value;
    }

    Options options;
    options.command = command == kImport ? Command::Import : Command::Check;
    auto dataFolder = FolderOf(data, kData, command, "the folder of the installation");
    if (!dataFolder) {
        return tl::unexpected(dataFolder.error());
    }
    options.data = std::move(*dataFolder);
    if (options.command == Command::Import) {
        auto cacheFolder = FolderOf(cache, kCache, command, "the folder of the cache");
        if (!cacheFolder) {
            return tl::unexpected(cacheFolder.error());
        }
        options.cache = std::move(*cacheFolder);
    }
    return options;
}

} // namespace muimport::app
