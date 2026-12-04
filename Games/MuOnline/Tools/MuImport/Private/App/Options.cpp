#include "MuImport/App/Options.hpp"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace muimport::app {

namespace core = nexum::core;

namespace {

constexpr std::string_view kCheck = "check";
constexpr std::string_view kImport = "import";
constexpr std::string_view kExport = "export";
constexpr std::string_view kData = "--data";
constexpr std::string_view kCache = "--cache";
constexpr std::string_view kModel = "--model";
constexpr std::string_view kTextures = "--textures";
constexpr std::string_view kOut = "--out";

// The options that each command takes.
[[nodiscard]] std::vector<std::string_view> OptionsOf(Command command) {
    switch (command) {
    case Command::Check:
        return {kData};
    case Command::Import:
        return {kData, kCache};
    case Command::Export:
        return {kCache, kModel, kTextures, kOut};
    }
    return {};
}

[[nodiscard]] std::optional<Command> CommandOf(std::string_view name) {
    if (name == kCheck) {
        return Command::Check;
    }
    if (name == kImport) {
        return Command::Import;
    }
    if (name == kExport) {
        return Command::Export;
    }
    return std::nullopt;
}

// An option and the value that came after it.
struct GivenOption {
    std::string_view option;
    std::string_view value;
};

// The value of an option that comes once, or none when it was not given.
[[nodiscard]] std::optional<std::string_view> ValueOf(const std::vector<GivenOption>& given,
                                                      std::string_view option) {
    const auto found = std::ranges::find(given, option, &GivenOption::option);
    if (found == given.end()) {
        return std::nullopt;
    }
    return found->value;
}

// The text of an option that the command needs: refused when it is missing or empty. `needs` says what the
// command needs, and `kind` what the value is.
[[nodiscard]] core::Result<std::string_view> NeededValue(const std::vector<GivenOption>& given,
                                                         std::string_view option, std::string_view command,
                                                         std::string_view needs, std::string_view kind) {
    const std::optional<std::string_view> value = ValueOf(given, option);
    if (!value) {
        return core::MakeError(std::string(option) + " is missing: " + std::string(command) + " needs " +
                               std::string(needs));
    }
    if (value->empty()) {
        return core::MakeError(std::string(option) + " needs " + std::string(kind) + ", not an empty text");
    }
    return *value;
}

// The options and their values, in the order they were given. Refuses an option that the command does not
// take, an argument that is not an option, an option without a value, and an option given twice, except
// --textures.
[[nodiscard]] core::Result<std::vector<GivenOption>>
ReadGiven(std::span<const std::string_view> given, std::string_view command,
          const std::vector<std::string_view>& accepted) {
    std::vector<GivenOption> options;
    for (std::size_t index = 0; index < given.size(); ++index) {
        const std::string_view argument = given[index];
        if (std::ranges::find(accepted, argument) == accepted.end()) {
            return core::MakeError(argument.starts_with("-")
                                       ? "unknown option '" + std::string(argument) + "' for " +
                                             std::string(command)
                                       : "unexpected argument '" + std::string(argument) + "'");
        }
        if (argument != kTextures && ValueOf(options, argument)) {
            return core::MakeError(std::string(argument) + " was given twice");
        }
        if (index + 1 == given.size()) {
            return core::MakeError(std::string(argument) + " needs a value");
        }
        ++index;
        options.push_back(GivenOption{.option = argument, .value = given[index]});
    }
    return options;
}

[[nodiscard]] core::Result<void> ReadImportOrCheck(const std::vector<GivenOption>& given,
                                                   std::string_view command, Options& options) {
    const auto data = NeededValue(given, kData, command, "the folder of the installation", "a folder");
    if (!data) {
        return tl::unexpected(data.error());
    }
    options.data = std::filesystem::path(std::string(*data));
    if (options.command == Command::Import) {
        const auto cache = NeededValue(given, kCache, command, "the folder of the cache", "a folder");
        if (!cache) {
            return tl::unexpected(cache.error());
        }
        options.cache = std::filesystem::path(std::string(*cache));
    }
    return {};
}

[[nodiscard]] core::Result<void> ReadExport(const std::vector<GivenOption>& given, std::string_view command,
                                            Options& options) {
    const auto cache = NeededValue(given, kCache, command, "the folder of the cache", "a folder");
    if (!cache) {
        return tl::unexpected(cache.error());
    }
    const auto model = NeededValue(given, kModel, command, "the name of a model in the cache", "a name");
    if (!model) {
        return tl::unexpected(model.error());
    }
    for (const GivenOption& option : given) {
        if (option.option != kTextures) {
            continue;
        }
        if (option.value.empty()) {
            return core::MakeError(std::string(kTextures) + " needs a folder, not an empty text");
        }
        options.textures.emplace_back(option.value);
    }
    const auto out = NeededValue(given, kOut, command, "the file of the glTF", "a file");
    if (!out) {
        return tl::unexpected(out.error());
    }
    options.cache = std::filesystem::path(std::string(*cache));
    options.model = std::string(*model);
    options.out = std::filesystem::path(std::string(*out));
    return {};
}

} // namespace

core::Result<Options> ParseOptions(std::span<const std::string_view> arguments) {
    if (arguments.size() < 2) {
        return core::MakeError("muimport needs a command");
    }
    const std::string_view name = arguments[1];
    const std::optional<Command> command = CommandOf(name);
    if (!command) {
        return core::MakeError("unknown command '" + std::string(name) + "'");
    }
    const auto given = ReadGiven(arguments.subspan(2), name, OptionsOf(*command));
    if (!given) {
        return tl::unexpected(given.error());
    }

    Options options;
    options.command = *command;
    auto read = *command == Command::Export ? ReadExport(*given, name, options)
                                            : ReadImportOrCheck(*given, name, options);
    if (!read) {
        return tl::unexpected(read.error());
    }
    return options;
}

} // namespace muimport::app
