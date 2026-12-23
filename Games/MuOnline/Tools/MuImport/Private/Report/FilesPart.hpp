#pragma once

// The part of the files in the report: how many files each command opened and how each one ended, by
// extension; what an import kept from the previous one; each refusal, failure and warning; and the files that
// were not opened.

#include <string>
#include <vector>

#include "MuImport/App/InstallationCheck.hpp"
#include "MuImport/App/InstallationImport.hpp"

namespace muimport::report {

// The files opened, not opened and not followed, in one line.
[[nodiscard]] std::string FilesText(const app::InstallationCheck& check);

// The files of each outcome, by extension and in all.
void AddOutcomes(std::string& text, const app::InstallationCheck& check);

// For each entry, whether the import kept it from the previous one.
[[nodiscard]] std::vector<bool> KeptFlags(const app::InstallationImport& imported);

// What the import did with the previous one: the files it converted, the ones it kept and the results it
// removed.
void AddKept(std::string& text, const app::InstallationImport& imported);

// Each refused and each failed file, with its reason.
void AddEnded(std::string& text, const app::InstallationCheck& check);

// How many warnings, and in how many files.
[[nodiscard]] std::string WarningsText(const app::InstallationCheck& check);

// Every message of every file, in the order of the files and of their messages.
void AddMessages(std::string& text, const app::InstallationCheck& check);

// How many files of each extension were not opened.
void AddNotOpened(std::string& text, const app::InstallationCheck& check);

} // namespace muimport::report
