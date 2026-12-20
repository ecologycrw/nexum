#pragma once

// The report of the commands (CA-12 of slice 3): a summary that the terminal shows at the end of the check
// and of the import, and the whole report that the import writes in the cache (CacheFolder.hpp,
// kImportReportName).
//
// Both show how many files were converted, were checked, were another content, were refused as the original
// game refuses them, or failed, by extension and in all, and, for the import, how many were converted in it
// and how many kept from the previous import; the counts of the models that the knowledge center measured,
// added up, each with the number of files that have it (ModelCounts.hpp); and each refusal and failure, with
// its file and its reason. The whole report also shows each warning with its file, the files that were not
// opened, by extension, the entries of the installation that were not followed and the results of the
// previous import that were removed. A kept file counts with what the index kept of it, its counts and
// messages included.
//
// The same import gives the same report, byte by byte: it has no time and no fingerprint of the installation,
// never shows the folder of the installation, and ends each line with "\n" on every system.

#include <cstdint>
#include <string>

#include "MuImport/App/InstallationCheck.hpp"
#include "MuImport/App/InstallationImport.hpp"

namespace muimport::report {

// The bytes, and the same in MiB, with one decimal, rounded down: "1572864 bytes (1.5 MiB)".
[[nodiscard]] std::string SizeText(std::uint64_t bytes);

// The summary of a check, with the size that the cache would have.
[[nodiscard]] std::string CheckSummary(const app::InstallationCheck& check);

// The summary of an import, with the size of the cache.
[[nodiscard]] std::string ImportSummary(const app::InstallationImport& imported);

// The whole report of an import.
[[nodiscard]] std::string ImportReport(const app::InstallationImport& imported);

} // namespace muimport::report
