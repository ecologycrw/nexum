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
// messages included, but in the part of the tables, below.
//
// Both also show, before the size of the cache, the part of the heights of the maps (the plan of slice 7, "O
// relatório"): for each mode of the folders (8 bits times 1.5, 8 bits times 3.0 and 24 bits) and in all, how
// many heights were converted, in an import how many in it and how many kept from the previous import, and
// how many failed, the kept ones included; how many files have each number of bits per cell that the index
// keeps, which are not among the counts of the models; and each warning of the heights, with its file. A
// height that failed is a failure of the command, as every failed file is (Commands.hpp).
//
// After the heights comes the part of the attributes of the maps (the plan of slice 8, "Os atributos no
// muimport", and CA-09): with 1 byte per cell, with 2 and in all, how many were converted, in an import how
// many in it and how many kept from the previous import, and how many failed, the kept ones included. The
// size of a file tells its bytes per cell, so a file that failed counts by them too, and one of another size,
// or that was not read, is not known. The summaries show only these totals. The whole report also shows a
// line for each map, in the order of the numbers of its folder and of its file, with how it ended, its bytes
// per cell and how many cells the client walks, the server lets be walked on and only the client walks
// (Mu/World/MapAttributes.hpp); and each warning of the attributes, with its file. A map kept from a cache of
// before these counts has its line without them. The counts that the index keeps of the attributes are not
// among the counts of the models. Attributes that failed are a failure of the command.
//
// After the attributes comes the part of the ground of the maps (the plan of slice 10, "O chão no cache", "O
// relatório", and CA-12): how many were converted, in an import how many in it and how many kept from the
// previous import, and how many failed, the kept ones included. The summaries show only these totals. The
// whole report also shows each map, in the order of the numbers of its folder, with how it ended, the cells
// where its two textures mix and, for each of its layers, the cells of each texture; and each warning of the
// ground, with its file. The counts that the index keeps of the ground are not among the counts of the
// models. Ground that failed is a failure of the command.
//
// After the ground comes the part of the data tables (the plan of slice 7, "O relatório", and CA-08): how
// many tables were the same as their profiles, how many had differences and how many failed, so were not
// checked; how many profiles and languages have no file, the minimap aside, which each map has or not; and
// how many .bmd that are not models and .cws are at a path without a profile. The whole report lists them:
// each table by profile and language, with its path, its size, the size of its records, the quantities of its
// header, its records, the stored and the computed checksums, and "the same as its profile" or each
// difference; each profile and language without a file, with the path of the profile; and each file without
// a profile, by path. The counts that the index keeps of a table are not among the counts of the models. A
// difference of a table is a warning, never a failure of the command.
//
// After the tables comes the part of the audio files (the plan of slice 7, "O relatório", and CA-09), the
// same in the summaries and in the whole report: how many are of each kind that their content gives, each WAV
// by its bits per sample and each MP3 by the version and the layer of its MPEG audio; how many were checked
// and how many failed, so were not read; how many have each number of channels and each sample rate, where a
// file whose header does not give the number, or that was not read, is not known; each warning, with its
// file; and the hash of each folder with audio files right below the data folder (AudioFolders.hpp). The
// counts that the index keeps of an audio file are not among the counts of the models, and the format of a
// WAV shows only in the warning of another WAV. A warning of an audio file is never a failure of the command.
//
// The part of the tables is the one exception to the rule of the kept files: it shows the check of the bytes
// of each table read in this command (InstallationCheck::tables), a kept one included, because the index
// keeps only its stored checksum and its records (the choice of the owner in T17 of slice 7). A kept table
// has the same size and SHA-256, and the import keeps it only with the same conversion version, so its check
// is the one that gave its entry.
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
