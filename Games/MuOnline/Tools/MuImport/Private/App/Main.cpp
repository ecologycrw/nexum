#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "MuImport/App/Installation.hpp"
#include "MuImport/App/InstallationCheck.hpp"
#include "MuImport/App/InstallationFingerprint.hpp"
#include "MuImport/App/InstallationImport.hpp"
#include "MuImport/App/Options.hpp"
#include "MuImport/Output/CacheFolder.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Core/Sha256.hpp"
#include "Nexum/Platform/FailureReports.hpp"

namespace {

using muimport::app::InstallationCheck;
using muimport::app::InstallationListing;
using muimport::app::Options;
using nexum::assets::CacheOutcome;
using nexum::core::Sha256Digest;

// The exit codes (CA-12 of slice 3): the command finished and no file failed; a file failed, the command did
// not finish or the installation changed while it ran; and the command line is wrong.
constexpr int kFinished = 0;
constexpr int kFailed = 1;
constexpr int kUsageError = 2;

constexpr std::uint64_t kMebibyte = std::uint64_t{1024} * 1024;

void WriteError(const std::string& message) {
    std::fputs(("muimport: " + message + "\n").c_str(), stderr);
}

void WriteLine(const std::string& line) {
    std::puts(line.c_str());
}

// The bytes, and the same in MiB, with one decimal, rounded down.
[[nodiscard]] std::string SizeText(std::uint64_t bytes) {
    return std::to_string(bytes) + " bytes (" + std::to_string(bytes / kMebibyte) + "." +
           std::to_string(bytes % kMebibyte * 10 / kMebibyte) + " MiB)";
}

[[nodiscard]] std::size_t CountOf(const InstallationCheck& check, CacheOutcome outcome) {
    std::size_t count = 0;
    for (const auto& entry : check.entries) {
        if (entry.outcome == outcome) {
            ++count;
        }
    }
    return count;
}

// A short summary of the files, with each file refused or failed and its reason, the last message of the
// file. The report of the slice replaces it (specs/0003-importador/tasks.md, T25).
void WriteSummary(std::string_view command, const InstallationCheck& check) {
    std::uint64_t notOpened = 0;
    for (const auto& [extension, count] : check.notOpened) {
        notOpened += count;
    }
    WriteLine("muimport " + std::string(command) + ": " + std::to_string(check.entries.size()) +
              " files opened, " + std::to_string(notOpened) + " not opened, " +
              std::to_string(check.notFollowed.size()) + " links and other entries not followed");
    WriteLine("  converted: " + std::to_string(CountOf(check, CacheOutcome::Converted)));
    WriteLine("  another content: " + std::to_string(CountOf(check, CacheOutcome::OtherContent)));
    WriteLine("  refused as the original game refuses them: " +
              std::to_string(CountOf(check, CacheOutcome::Refused)));
    WriteLine("  failed: " + std::to_string(CountOf(check, CacheOutcome::Failed)));
    for (const auto& entry : check.entries) {
        if (entry.outcome == CacheOutcome::Refused || entry.outcome == CacheOutcome::Failed) {
            const std::string how = entry.outcome == CacheOutcome::Refused ? "refused" : "failed";
            WriteLine(entry.source + ": " + how + ": " + entry.messages.back());
        }
    }
}

// Lists the installation and writes its fingerprint, at the start or at the end of the command (`when`).
[[nodiscard]] std::optional<Sha256Digest> WriteFingerprint(const std::filesystem::path& data,
                                                           const InstallationListing& listing,
                                                           std::string_view when) {
    const auto fingerprint = muimport::app::FingerprintOf(data, listing);
    if (!fingerprint) {
        WriteError("could not take the fingerprint of the installation at the " + std::string(when) + ": " +
                   fingerprint.error().message);
        return std::nullopt;
    }
    WriteLine("The fingerprint of the installation at the " + std::string(when) + ": " +
              nexum::core::ToString(*fingerprint));
    return *fingerprint;
}

// Whether the installation is as it was at the start of the command, with the same fingerprint.
[[nodiscard]] bool UnchangedSince(const std::filesystem::path& data, const Sha256Digest& start) {
    const auto listing = muimport::app::ListInstallation(data);
    if (!listing) {
        WriteError("could not list the installation at the end: " + listing.error().message);
        return false;
    }
    const auto end = WriteFingerprint(data, *listing, "end");
    if (!end) {
        return false;
    }
    if (*end != start) {
        WriteError(
            "the installation changed while the command ran: its fingerprint at the end is not the one "
            "at the start");
        return false;
    }
    return true;
}

// The listing of the installation and its fingerprint at the start of the command.
struct Start {
    InstallationListing listing;
    Sha256Digest fingerprint;
};

[[nodiscard]] std::optional<Start> StartOf(const std::filesystem::path& data) {
    auto listing = muimport::app::ListInstallation(data);
    if (!listing) {
        WriteError(listing.error().message);
        return std::nullopt;
    }
    const auto fingerprint = WriteFingerprint(data, *listing, "start");
    if (!fingerprint) {
        return std::nullopt;
    }
    return Start{.listing = std::move(*listing), .fingerprint = *fingerprint};
}

// muimport check: reads and checks every file of the installation, as the import does, and shows the size the
// cache would have, without writing anything.
[[nodiscard]] int RunCheck(const Options& options) {
    const auto start = StartOf(options.data);
    if (!start) {
        return kFailed;
    }
    const auto check = muimport::app::CheckInstallation(options.data, start->listing);
    if (!check) {
        WriteError(check.error().message);
        return kFailed;
    }
    WriteSummary("check", *check);
    WriteLine("The cache would have " + SizeText(check->cacheSize) + ". Nothing was written.");
    const bool unchanged = UnchangedSince(options.data, start->fingerprint);
    return unchanged && CountOf(*check, CacheOutcome::Failed) == 0 ? kFinished : kFailed;
}

// muimport import: converts the files of the installation into the cache, keeps what did not change, removes
// the results that the installation no longer gives, and writes the index last.
[[nodiscard]] int RunImport(const Options& options) {
    auto cache = muimport::output::CacheFolder::Check(options.data, options.cache);
    if (!cache) {
        WriteError(cache.error().message);
        return kUsageError;
    }
    if (auto created = cache->Create(); !created) {
        WriteError(created.error().message);
        return kFailed;
    }
    const auto start = StartOf(options.data);
    if (!start) {
        return kFailed;
    }
    const auto imported = muimport::app::ImportInstallation(options.data, start->listing, *cache);
    if (!imported) {
        WriteError("the import did not finish, and the index of the cache was not written: " +
                   imported.error().message);
        return kFailed;
    }
    WriteSummary("import", imported->check);
    WriteLine("  kept from the previous import, without converting them again: " +
              std::to_string(imported->kept.size()));
    WriteLine("  results of the previous import removed: " + std::to_string(imported->removed.size()));
    WriteLine("The cache has " + SizeText(imported->check.cacheSize) + ".");
    const bool unchanged = UnchangedSince(options.data, start->fingerprint);
    return unchanged && CountOf(imported->check, CacheOutcome::Failed) == 0 ? kFinished : kFailed;
}

} // namespace

// muimport check --data FOLDER and muimport import --data FOLDER --cache FOLDER (CA-11 of slice 3). Both end
// with 0 when no file failed and the installation did not change. The output never shows the folder of the
// installation (the plan of slice 3, item 12).
int main(int argc, char* argv[]) {
    nexum::platform::WriteFailuresAsTextWhenAsked();
    const std::span<char*> given(argv, static_cast<std::size_t>(argc));
    const std::vector<std::string_view> arguments(given.begin(), given.end());
    const auto options = muimport::app::ParseOptions(arguments);
    if (!options) {
        WriteError(options.error().message);
        std::fputs(std::string(muimport::app::kUsage).c_str(), stderr);
        return kUsageError;
    }
    if (auto folder = muimport::app::CheckInstallationFolder(options->data); !folder) {
        WriteError(folder.error().message);
        return kUsageError;
    }
    return options->command == muimport::app::Command::Import ? RunImport(*options) : RunCheck(*options);
}
