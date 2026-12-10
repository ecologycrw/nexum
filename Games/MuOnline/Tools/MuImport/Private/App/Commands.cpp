#include "MuImport/App/Commands.hpp"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"
#include "MuImport/App/Installation.hpp"
#include "MuImport/App/InstallationCheck.hpp"
#include "MuImport/App/InstallationFingerprint.hpp"
#include "MuImport/App/InstallationImport.hpp"
#include "MuImport/App/ModelExport.hpp"
#include "MuImport/App/Options.hpp"
#include "MuImport/Output/CacheFolder.hpp"
#include "MuImport/Report/ImportReport.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Sha256.hpp"
#include "Nexum/Platform/FileBytes.hpp"

namespace muimport::app {

namespace {

using nexum::assets::CacheOutcome;
using nexum::core::Sha256Digest;

void WriteError(CommandOutput& output, std::string_view message) {
    output.WriteError("muimport: " + std::string(message) + "\n");
}

void WriteLine(CommandOutput& output, std::string_view line) {
    output.WriteOutput(std::string(line) + "\n");
}

[[nodiscard]] bool AnyFailed(const InstallationCheck& check) {
    return std::ranges::any_of(check.entries, [](const nexum::assets::CacheEntry& entry) {
        return entry.outcome == CacheOutcome::Failed;
    });
}

// Writes the fingerprint of the installation, at the start or at the end of the command (`when`).
[[nodiscard]] std::optional<Sha256Digest> WriteFingerprint(CommandOutput& output,
                                                           const std::filesystem::path& data,
                                                           const InstallationListing& listing,
                                                           std::string_view when) {
    const auto fingerprint = FingerprintOf(data, listing);
    if (!fingerprint) {
        WriteError(output, "could not take the fingerprint of the installation at the " + std::string(when) +
                               ": " + fingerprint.error().message);
        return std::nullopt;
    }
    WriteLine(output, "The fingerprint of the installation at the " + std::string(when) + ": " +
                          nexum::core::ToString(*fingerprint));
    return *fingerprint;
}

// Whether the installation is as it was at the start of the command, with the same fingerprint.
[[nodiscard]] bool UnchangedSince(CommandOutput& output, const std::filesystem::path& data,
                                  const Sha256Digest& start) {
    const auto listing = ListInstallation(data);
    if (!listing) {
        WriteError(output, "could not list the installation at the end: " + listing.error().message);
        return false;
    }
    const auto end = WriteFingerprint(output, data, *listing, "end");
    if (!end) {
        return false;
    }
    if (*end != start) {
        WriteError(output, "the installation changed while the command ran: its fingerprint at the end is "
                           "not the one at the start");
        return false;
    }
    return true;
}

// The listing of the installation and its fingerprint at the start of the command.
struct Start {
    InstallationListing listing;
    Sha256Digest fingerprint;
};

[[nodiscard]] std::optional<Start> StartOf(CommandOutput& output, const std::filesystem::path& data) {
    auto listing = ListInstallation(data);
    if (!listing) {
        WriteError(output, listing.error().message);
        return std::nullopt;
    }
    const auto fingerprint = WriteFingerprint(output, data, *listing, "start");
    if (!fingerprint) {
        return std::nullopt;
    }
    return Start{.listing = std::move(*listing), .fingerprint = *fingerprint};
}

// muimport check: reads and checks every file of the installation, as the import does, and shows the size the
// cache would have, without writing anything.
[[nodiscard]] int RunCheck(const Options& options, CommandOutput& output) {
    const auto start = StartOf(output, options.data);
    if (!start) {
        return kExitFailed;
    }
    const auto check = CheckInstallation(options.data, start->listing);
    if (!check) {
        WriteError(output, check.error().message);
        return kExitFailed;
    }
    output.WriteOutput(report::CheckSummary(*check));
    const bool unchanged = UnchangedSince(output, options.data, start->fingerprint);
    return unchanged && !AnyFailed(*check) ? kExitFinished : kExitFailed;
}

// muimport import: converts the files of the installation into the cache, keeps what did not change, removes
// the results that the installation no longer gives, writes the index, and then the report.
[[nodiscard]] int RunImport(const Options& options, CommandOutput& output) {
    auto cache = muimport::output::CacheFolder::Check(options.data, options.cache);
    if (!cache) {
        WriteError(output, cache.error().message);
        return kExitUsageError;
    }
    if (auto created = cache->Create(); !created) {
        WriteError(output, created.error().message);
        return kExitFailed;
    }
    const auto start = StartOf(output, options.data);
    if (!start) {
        return kExitFailed;
    }
    const auto imported = ImportInstallation(options.data, start->listing, *cache);
    if (!imported) {
        WriteError(output, "the import did not finish, and the index of the cache was not written: " +
                               imported.error().message);
        return kExitFailed;
    }
    const auto written = cache->WriteReport(report::ImportReport(*imported));
    output.WriteOutput(report::ImportSummary(*imported));
    if (written) {
        WriteLine(output, "The whole report is " + std::string(muimport::output::kImportReportName) +
                              ", in the cache.");
    } else {
        WriteError(output,
                   "the report of the import could not be written in the cache: " + written.error().message);
    }
    const bool unchanged = UnchangedSince(output, options.data, start->fingerprint);
    return written && unchanged && !AnyFailed(imported->check) ? kExitFinished : kExitFailed;
}

// "1 bone" or "2 bones".
[[nodiscard]] std::string Counted(std::size_t count, std::string_view one, std::string_view many) {
    return std::to_string(count) + " " + std::string(count == 1 ? one : many);
}

// The paths in the cache of the model and of the folders of textures that the export was given.
struct ExportPaths {
    std::string model;
    std::vector<std::string> textureFolders;
};

// The paths, or the reason why a name does not make a path of the cache.
[[nodiscard]] nexum::core::Result<ExportPaths> ExportPathsOf(const Options& options) {
    ExportPaths paths;
    auto model = mu::assets::ModelPathOf(options.model);
    if (!model) {
        return tl::unexpected(model.error());
    }
    paths.model = std::move(*model);
    for (const std::string& folder : options.textures) {
        auto path = mu::assets::TextureFolderPathOf(folder);
        if (!path) {
            return tl::unexpected(path.error());
        }
        paths.textureFolders.push_back(std::move(*path));
    }
    return paths;
}

// muimport export: writes the glTF of a model of the cache, reading only the cache.
[[nodiscard]] int RunExport(const Options& options, CommandOutput& output) {
    const auto cache = muimport::output::CacheFolder::Open(options.cache);
    if (!cache) {
        WriteError(output, cache.error().message);
        return kExitUsageError;
    }
    const auto paths = ExportPathsOf(options);
    if (!paths) {
        WriteError(output, paths.error().message);
        return kExitUsageError;
    }
    if (auto outside = cache->CheckOutside(options.out); !outside) {
        WriteError(output, outside.error().message);
        return kExitUsageError;
    }
    const auto exported = ExportModel(*cache, paths->model, paths->textureFolders);
    if (!exported) {
        WriteError(output, exported.error().message);
        return kExitFailed;
    }
    for (const std::string& line : exported->lines) {
        WriteLine(output, line);
    }
    for (const std::string& error : exported->errors) {
        WriteError(output, error);
    }
    if (auto written = nexum::platform::WriteFileBytes(options.out, exported->glb); !written) {
        WriteError(output, "the glTF could not be written: " + written.error().message);
        return kExitFailed;
    }
    WriteLine(output, "The glTF was written, with " + Counted(exported->bones, "bone", "bones") + ", " +
                          Counted(exported->meshes, "mesh", "meshes") + ", " +
                          Counted(exported->animations, "animation", "animations") + " and " +
                          Counted(exported->images, "image", "images") + ".");
    return exported->errors.empty() ? kExitFinished : kExitFailed;
}

} // namespace

int RunCommand(std::span<const std::string_view> arguments, CommandOutput& output) {
    const auto options = ParseOptions(arguments);
    if (!options) {
        WriteError(output, options.error().message);
        output.WriteError(kUsage);
        return kExitUsageError;
    }
    if (options->command == Command::Export) {
        return RunExport(*options, output);
    }
    if (auto folder = CheckInstallationFolder(options->data); !folder) {
        WriteError(output, folder.error().message);
        return kExitUsageError;
    }
    return options->command == Command::Import ? RunImport(*options, output) : RunCheck(*options, output);
}

} // namespace muimport::app
