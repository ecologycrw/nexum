#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "MuImport/App/Installation.hpp"
#include "MuImport/App/InstallationCheck.hpp"
#include "MuImport/App/Options.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Platform/FailureReports.hpp"

namespace {

using nexum::assets::CacheOutcome;

// The exit codes (CA-12 of slice 3): a file failed or the command did not finish, and the command line is
// wrong.
constexpr int kFailed = 1;
constexpr int kUsageError = 2;

constexpr std::uint64_t kMebibyte = std::uint64_t{1024} * 1024;

void WriteError(const std::string& message) {
    std::fputs(("muimport: " + message + "\n").c_str(), stderr);
}

void WriteLine(const std::string& line) {
    std::puts(line.c_str());
}

// The bytes in MiB, with one decimal, rounded down.
[[nodiscard]] std::string Mebibytes(std::uint64_t bytes) {
    return std::to_string(bytes / kMebibyte) + "." + std::to_string(bytes % kMebibyte * 10 / kMebibyte);
}

[[nodiscard]] std::size_t CountOf(const muimport::app::InstallationCheck& check, CacheOutcome outcome) {
    std::size_t count = 0;
    for (const auto& entry : check.entries) {
        if (entry.outcome == outcome) {
            ++count;
        }
    }
    return count;
}

// A short summary of the check, with each file refused or failed and its reason, the last message of the
// file. The report of the slice replaces it (specs/0003-importador/tasks.md, T25).
void WriteSummary(const muimport::app::InstallationCheck& check) {
    std::uint64_t notOpened = 0;
    for (const auto& [extension, count] : check.notOpened) {
        notOpened += count;
    }
    WriteLine("muimport check: " + std::to_string(check.entries.size()) + " files opened, " +
              std::to_string(notOpened) + " not opened, " + std::to_string(check.notFollowed.size()) +
              " links and other entries not followed");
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
    WriteLine("The cache would have " + std::to_string(check.cacheSize) + " bytes (" +
              Mebibytes(check.cacheSize) + " MiB). Nothing was written.");
}

} // namespace

// muimport check --data FOLDER: reads and checks every file of the installation, as the import does, and
// shows the size the cache would have, without writing anything (CA-11 of slice 3). It ends with 0 when no
// file failed. The output never shows the folder of the installation (the plan of slice 3, item 12).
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

    const auto listing = muimport::app::ListInstallation(options->data);
    if (!listing) {
        WriteError(listing.error().message);
        return kFailed;
    }
    const auto check = muimport::app::CheckInstallation(options->data, *listing);
    if (!check) {
        WriteError(check.error().message);
        return kFailed;
    }
    WriteSummary(*check);
    return CountOf(*check, CacheOutcome::Failed) == 0 ? 0 : kFailed;
}
