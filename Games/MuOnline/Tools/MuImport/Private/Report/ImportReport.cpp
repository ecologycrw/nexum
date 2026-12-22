#include "MuImport/Report/ImportReport.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "MuImport/App/CacheNames.hpp"
#include "MuImport/Convert/ConversionVersion.hpp"
#include "MuImport/Convert/FileConversion.hpp"
#include "MuImport/Convert/HeightConversion.hpp"
#include "MuImport/Convert/ModelCounts.hpp"
#include "MuImport/Formats/Audio/AudioIdentity.hpp"
#include "MuImport/Formats/Height/HeightFile.hpp"
#include "MuImport/Formats/Table/TableCheck.hpp"
#include "MuImport/Formats/Table/TableProfile.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace muimport::report {

namespace {

using app::InstallationCheck;
using app::InstallationImport;
using formats::AudioKind;
using formats::HeightMode;
using formats::TableIdentity;
using nexum::assets::CacheEntry;
using nexum::assets::CacheOutcome;

constexpr std::uint64_t kMebibyte = std::uint64_t{1024} * 1024;

void AddLine(std::string& text, std::string_view line) {
    text += line;
    text += '\n';
}

[[nodiscard]] std::string Number(std::uint64_t value) {
    return std::to_string(value);
}

// "1 file" or "2 files".
[[nodiscard]] std::string Files(std::uint64_t count) {
    return Number(count) + (count == 1 ? " file" : " files");
}

// The sum, which stops at the largest number instead of turning around: the counts of a previous index come
// from outside.
[[nodiscard]] std::uint64_t Plus(std::uint64_t sum, std::uint64_t value) {
    return value > std::numeric_limits<std::uint64_t>::max() - sum ? std::numeric_limits<std::uint64_t>::max()
                                                                   : sum + value;
}

// The extension, or what stands for a file without one.
[[nodiscard]] std::string ExtensionLabel(const std::string& extension) {
    return extension.empty() ? "without an extension" : extension;
}

// How a refused or a failed file ended.
[[nodiscard]] std::string_view EndOf(CacheOutcome outcome) {
    return outcome == CacheOutcome::Refused ? "refused as the original game refuses it" : "failed";
}

[[nodiscard]] bool Ended(const CacheEntry& entry) {
    return entry.outcome == CacheOutcome::Refused || entry.outcome == CacheOutcome::Failed;
}

// The warnings of an entry: every message but the reason of a refusal or of a failure, which comes last.
[[nodiscard]] std::size_t WarningCount(const CacheEntry& entry) {
    if (!Ended(entry)) {
        return entry.messages.size();
    }
    return entry.messages.empty() ? 0 : entry.messages.size() - 1;
}

// A line for each warning of an entry, with its file, in the order of its messages.
[[nodiscard]] std::vector<std::string> WarningLines(const CacheEntry& entry) {
    const std::size_t count = WarningCount(entry);
    std::vector<std::string> lines;
    lines.reserve(count);
    for (std::size_t at = 0; at < count; ++at) {
        lines.push_back(entry.source + ": warning: " + entry.messages[at]);
    }
    return lines;
}

// The line of a refused or a failed entry, with its reason. A previous index may have kept one without a
// reason.
[[nodiscard]] std::string EndedLine(const CacheEntry& entry) {
    const std::string reason =
        entry.messages.empty() ? "(the index of the cache has no reason)" : entry.messages.back();
    return "  " + entry.source + ": " + std::string(EndOf(entry.outcome)) + ": " + reason;
}

// The files of each outcome.
struct Outcomes {
    std::uint64_t converted = 0;
    std::uint64_t checked = 0;
    std::uint64_t otherContent = 0;
    std::uint64_t refused = 0;
    std::uint64_t failed = 0;

    void Add(CacheOutcome outcome) {
        switch (outcome) {
        case CacheOutcome::Converted:
            ++converted;
            break;
        case CacheOutcome::Checked:
            ++checked;
            break;
        case CacheOutcome::OtherContent:
            ++otherContent;
            break;
        case CacheOutcome::Refused:
            ++refused;
            break;
        case CacheOutcome::Failed:
            ++failed;
            break;
        }
    }

    [[nodiscard]] std::string Text() const {
        return Number(converted) + " converted, " + Number(checked) + " checked, " + Number(otherContent) +
               " another content, " + Number(refused) + " refused as the original game refuses them, " +
               Number(failed) + " failed";
    }
};

[[nodiscard]] std::uint64_t NotOpened(const InstallationCheck& check) {
    std::uint64_t count = 0;
    for (const auto& [extension, files] : check.notOpened) {
        count = Plus(count, files);
    }
    return count;
}

[[nodiscard]] std::string FilesText(const InstallationCheck& check) {
    return Number(check.entries.size()) + " files opened, " + Number(NotOpened(check)) + " not opened, " +
           Number(check.notFollowed.size()) + " links and other entries not followed";
}

void AddOutcomes(std::string& text, const InstallationCheck& check) {
    std::map<std::string, Outcomes> byExtension;
    Outcomes all;
    for (const CacheEntry& entry : check.entries) {
        byExtension[app::ExtensionOf(entry.source)].Add(entry.outcome);
        all.Add(entry.outcome);
    }
    AddLine(text, "Outcomes, by extension:");
    for (const auto& [extension, outcomes] : byExtension) {
        AddLine(text, "  " + ExtensionLabel(extension) + ": " + outcomes.Text());
    }
    AddLine(text, "  in all: " + all.Text());
}

// For each entry, whether the import kept it from the previous one.
[[nodiscard]] std::vector<bool> KeptFlags(const InstallationImport& imported) {
    std::vector<bool> kept(imported.check.entries.size(), false);
    for (const std::size_t at : imported.kept) {
        if (at < kept.size()) {
            kept[at] = true;
        }
    }
    return kept;
}

// What the import did with the previous one: the files it converted, the ones it kept and the results it
// removed.
void AddKept(std::string& text, const InstallationImport& imported) {
    const std::vector<bool> kept = KeptFlags(imported);
    std::uint64_t convertedNow = 0;
    for (std::size_t at = 0; at < kept.size(); ++at) {
        if (!kept[at] && imported.check.entries[at].outcome == CacheOutcome::Converted) {
            ++convertedNow;
        }
    }
    AddLine(text, "  converted in this import: " + Number(convertedNow));
    AddLine(text, "  kept from the previous import, without converting them again: " +
                      Number(imported.kept.size()));
    AddLine(text, "  results of the previous import removed: " + Number(imported.removed.size()));
}

// The sum of a count and the files that have it.
struct CountSum {
    std::uint64_t total = 0;
    std::uint64_t files = 0;
};

void AddCountLine(std::string& text, std::string_view name, const CountSum& sum) {
    AddLine(text, "  " + std::string(name) + ": " + Number(sum.total) + ", in " + Files(sum.files));
}

// The mode of the heights of a map, by the folder of its path, and nothing for any other file.
[[nodiscard]] std::optional<HeightMode> HeightModeOfEntry(const CacheEntry& entry) {
    const std::optional<convert::SourceKind> kind = app::SourceKindOf(entry.source);
    return kind ? convert::HeightModeOf(*kind) : std::nullopt;
}

// Whether a count of an entry is the bits of the heights of a map, which the part of the heights shows.
[[nodiscard]] bool IsHeightBits(const CacheEntry& entry, const nexum::assets::CacheCount& count) {
    return count.name == convert::kCountHeightBits && HeightModeOfEntry(entry).has_value();
}

// Whether a count of an entry is one that a data table keeps in the index: the part of the tables shows it,
// from the check of the table.
[[nodiscard]] bool IsTableCount(const CacheEntry& entry, const nexum::assets::CacheCount& count) {
    return (count.name == convert::kCountTableChecksum || count.name == convert::kCountTableRecords) &&
           formats::TableIdentityOf(entry.source).has_value();
}

// Whether an entry is an audio file, which its extension tells.
[[nodiscard]] bool IsAudioFile(const CacheEntry& entry) {
    const std::optional<convert::SourceKind> kind = app::SourceKindOf(entry.source);
    return kind && convert::AudioExtensionOf(*kind);
}

// The counts that the index keeps of an identified audio file.
constexpr std::array<std::string_view, 7> kAudioCountNames{
    convert::kCountAudioKind,       convert::kCountAudioBitsPerSample, convert::kCountAudioChannels,
    convert::kCountAudioWavFormat,  convert::kCountAudioMpegLayer,     convert::kCountAudioSampleRate,
    convert::kCountAudioMpegVersion};

// Whether a count of an entry is one that an audio file keeps in the index: the part of the audio files shows
// them all but the format of a WAV, which only the warning of another WAV gives.
[[nodiscard]] bool IsAudioCount(const CacheEntry& entry, const nexum::assets::CacheCount& count) {
    return std::ranges::find(kAudioCountNames, std::string_view(count.name)) != kAudioCountNames.end() &&
           IsAudioFile(entry);
}

// Each count of the models, in the order of ModelCounts.hpp, and then any other name that a previous index
// kept, in the order of its bytes. The bits of the heights of the maps are in the part of the heights, the
// counts of the data tables in the part of the tables, and the ones of the audio files in their part.
void AddCounts(std::string& text, const InstallationCheck& check) {
    std::map<std::string, CountSum, std::less<>> sums;
    for (const CacheEntry& entry : check.entries) {
        for (const auto& count : entry.counts) {
            if (IsHeightBits(entry, count) || IsTableCount(entry, count) || IsAudioCount(entry, count)) {
                continue;
            }
            CountSum& sum = sums[count.name];
            sum.total = Plus(sum.total, count.value);
            ++sum.files;
        }
    }
    AddLine(text, "The counts of the models:");
    for (const std::string_view name : convert::kModelCountNames) {
        const auto found = sums.find(name);
        AddCountLine(text, name, found == sums.end() ? CountSum{} : found->second);
        if (found != sums.end()) {
            sums.erase(found);
        }
    }
    for (const auto& [name, sum] : sums) {
        AddCountLine(text, name, sum);
    }
}

void AddEnded(std::string& text, const InstallationCheck& check) {
    AddLine(text, "Refused and failed files:");
    bool any = false;
    for (const CacheEntry& entry : check.entries) {
        if (Ended(entry)) {
            AddLine(text, EndedLine(entry));
            any = true;
        }
    }
    if (!any) {
        AddLine(text, "  none");
    }
}

[[nodiscard]] std::string WarningsText(const InstallationCheck& check) {
    std::uint64_t warnings = 0;
    std::uint64_t files = 0;
    for (const CacheEntry& entry : check.entries) {
        const std::size_t count = WarningCount(entry);
        warnings += count;
        if (count > 0) {
            ++files;
        }
    }
    return "Warnings: " + Number(warnings) + ", in " + Files(files) + ".";
}

// Every message of every file, in the order of the files and of their messages.
void AddMessages(std::string& text, const InstallationCheck& check) {
    AddLine(text, "Refusals, failures and warnings, by file:");
    bool any = false;
    for (const CacheEntry& entry : check.entries) {
        for (const std::string& line : WarningLines(entry)) {
            AddLine(text, "  " + line);
            any = true;
        }
        if (Ended(entry)) {
            AddLine(text, EndedLine(entry));
            any = true;
        }
    }
    if (!any) {
        AddLine(text, "  none");
    }
}

// A title and one line for each item, or "none".
void AddList(std::string& text, std::string_view title, const std::vector<std::string>& items) {
    AddLine(text, title);
    for (const std::string& item : items) {
        AddLine(text, "  " + item);
    }
    if (items.empty()) {
        AddLine(text, "  none");
    }
}

void AddNotOpened(std::string& text, const InstallationCheck& check) {
    std::vector<std::string> lines;
    lines.reserve(check.notOpened.size());
    for (const auto& [extension, files] : check.notOpened) {
        lines.push_back(ExtensionLabel(extension) + ": " + Number(files));
    }
    AddList(text, "Files not opened, by extension:", lines);
}

// The modes of the heights of the maps, in the order of the report, each with its name.
struct HeightModeName {
    HeightMode mode;
    std::string_view name;
};

constexpr std::array<HeightModeName, 3> kHeightModeNames{{
    {.mode = HeightMode::EightBits, .name = "8 bits, times 1.5"},
    {.mode = HeightMode::EightBitsTimesThree, .name = "8 bits, times 3.0"},
    {.mode = HeightMode::TwentyFourBits, .name = "24 bits"},
}};

// The heights of the maps of one mode, or of all (the plan of slice 7, "O relatório"): the ones converted in
// this import, which in a check are all the converted ones; the converted ones kept from the previous import;
// the failed ones, the kept ones included, because a height that failed fails every import until its file
// changes; and the ones with another outcome, which the conversion never gives and only a previous index can
// keep, so that every height counts.
struct HeightOutcomes {
    std::uint64_t converted = 0;
    std::uint64_t kept = 0;
    std::uint64_t failed = 0;
    std::uint64_t other = 0;

    void Add(CacheOutcome outcome, bool keptBefore) {
        if (outcome == CacheOutcome::Failed) {
            ++failed;
        } else if (outcome != CacheOutcome::Converted) {
            ++other;
        } else if (keptBefore) {
            ++kept;
        } else {
            ++converted;
        }
    }

    // The text of an import, with the kept heights, or of a check (`import` false), without them.
    [[nodiscard]] std::string Text(bool import) const {
        std::string text = import ? Number(converted) + " converted in this import, " + Number(kept) +
                                        " kept from the previous import, "
                                  : Number(converted) + " converted, ";
        text += Number(failed) + " failed";
        if (other > 0) {
            text += ", " + Number(other) + " with another outcome";
        }
        return text;
    }
};

// The part of the heights of the maps (the plan of slice 7, "O relatório"): the heights of each mode and of
// all, by outcome; the files of each number of bits per cell that the index keeps (kCountHeightBits); and the
// warnings of each file, in the order of the files. `kept` has a flag for each entry of an import, and is
// null in a check.
void AddHeights(std::string& text, const InstallationCheck& check, const std::vector<bool>* kept) {
    std::map<HeightMode, HeightOutcomes> byMode;
    HeightOutcomes all;
    std::map<std::uint64_t, std::uint64_t> filesByBits;
    std::vector<std::string> warnings;
    for (std::size_t at = 0; at < check.entries.size(); ++at) {
        const CacheEntry& entry = check.entries[at];
        const std::optional<HeightMode> mode = HeightModeOfEntry(entry);
        if (!mode) {
            continue;
        }
        const bool keptBefore = kept != nullptr && at < kept->size() && (*kept)[at];
        byMode[*mode].Add(entry.outcome, keptBefore);
        all.Add(entry.outcome, keptBefore);
        for (const auto& count : entry.counts) {
            if (count.name == convert::kCountHeightBits) {
                ++filesByBits[count.value];
            }
        }
        std::ranges::move(WarningLines(entry), std::back_inserter(warnings));
    }

    const bool import = kept != nullptr;
    AddLine(text, "The heights of the maps, by mode:");
    for (const HeightModeName& mode : kHeightModeNames) {
        AddLine(text, "  " + std::string(mode.name) + ": " + byMode[mode.mode].Text(import));
    }
    AddLine(text, "  in all: " + all.Text(import));
    std::vector<std::string> bits;
    bits.reserve(filesByBits.size());
    for (const auto& [value, files] : filesByBits) {
        bits.push_back(Number(value) + " bits: " + Files(files));
    }
    AddList(text, "The heights of the maps, by bits per cell:", bits);
    AddList(text, "The warnings of the heights of the maps, by file:", warnings);
}

// "0x" and the 8 hexadecimal digits of a checksum, in capital letters, as the warnings of the tables write
// it.
[[nodiscard]] std::string ChecksumText(std::uint32_t value) {
    constexpr std::string_view kHexDigits = "0123456789ABCDEF";
    constexpr std::size_t kDigits = 8;
    std::string text(kDigits, '0');
    for (std::size_t index = kDigits; index > 0; --index) {
        text[index - 1] = kHexDigits[value % 16U];
        value /= 16U;
    }
    return "0x" + text;
}

// "Gate", or "Skill, Por" for a table of a language.
[[nodiscard]] std::string TableLabel(const TableIdentity& identity) {
    std::string label(formats::TableProfileName(identity.profile));
    if (identity.language) {
        label += ", " + std::string(formats::TableLanguageName(*identity.language));
    }
    return label;
}

// The place of a table in the part of the tables: the order of formats::TableIdentities, by profile and then
// without a language, in Eng, in Por and in Spn.
[[nodiscard]] std::pair<int, int> TableOrder(const TableIdentity& identity) {
    return {static_cast<int>(identity.profile),
            identity.language ? static_cast<int>(*identity.language) : -1};
}

// The numbers of the check of a table, each where the check gives it: its size, the size of its records, the
// quantities of its header, its records, and the stored and the computed checksums.
[[nodiscard]] std::string TableNumbers(const formats::TableCheck& check) {
    std::string text = Number(check.size) + (check.size == 1 ? " byte" : " bytes");
    if (check.recordSize) {
        text += ", records of " + Number(*check.recordSize) + " bytes";
    }
    for (const formats::TableQuantity& quantity : check.quantities) {
        text += ", " + std::string(quantity.name) + " = " + std::to_string(quantity.value);
    }
    if (check.records) {
        text += ", " + Number(*check.records) + (*check.records == 1 ? " record" : " records");
    }
    if (check.storedChecksum) {
        text += ", the stored checksum " + ChecksumText(*check.storedChecksum);
    }
    if (check.computedChecksum) {
        text += ", the computed checksum " + ChecksumText(*check.computedChecksum);
    }
    return text;
}

// Whether an entry is a .bmd that is not a model, or a .cws, at a path without a profile.
[[nodiscard]] bool IsWithoutProfile(const CacheEntry& entry) {
    const std::string extension = app::ExtensionOf(entry.source);
    return (extension == "bmd" || extension == "cws") && entry.outcome == CacheOutcome::OtherContent &&
           !formats::TableIdentityOf(entry.source).has_value();
}

// A data table found in the entries, by its path.
struct FoundTable {
    TableIdentity identity;
    std::size_t entry = 0;
};

// The line of a table found, and the line of each of its differences. Without a check, the table was not
// read, and it has failed.
[[nodiscard]] std::vector<std::string> FoundTableLines(const FoundTable& table, const CacheEntry& entry,
                                                       const formats::TableCheck* check) {
    std::string line = "  " + TableLabel(table.identity) + ": " + entry.source + ", ";
    if (check == nullptr) {
        return {line + "failed, so it was not checked"};
    }
    line += TableNumbers(*check);
    if (check->warnings.empty()) {
        return {line + ", the same as its profile"};
    }
    const std::size_t differences = check->warnings.size();
    std::vector<std::string> lines{line + ", " + Number(differences) +
                                   (differences == 1 ? " difference:" : " differences:")};
    for (const std::string& warning : check->warnings) {
        lines.push_back("    " + warning);
    }
    return lines;
}

// A title with its count, and, when `withItems`, one line for each item, or "none".
void AddCountedList(std::string& text, const std::string& title, const std::vector<std::string>& items,
                    bool withItems) {
    AddLine(text, title);
    if (!withItems) {
        return;
    }
    for (const std::string& item : items) {
        AddLine(text, item);
    }
    if (items.empty()) {
        AddLine(text, "  none");
    }
}

// The part of the data tables (the plan of slice 7, "O relatório"): each table found, by profile and
// language, with its path and the numbers and the differences of the check of its bytes in this command
// (InstallationCheck::tables), or the same as its profile; the profiles and languages without a file, with
// the path of the profile, without the minimap, which each map has or not; and the .bmd that are not models
// and the .cws, without a profile, by path. With `withItems` false, only the title of each list, with its
// counts.
void AddTables(std::string& text, const InstallationCheck& check, bool withItems) {
    std::vector<const formats::TableCheck*> checks(check.entries.size(), nullptr);
    for (const app::CheckedTable& table : check.tables) {
        if (table.entry < checks.size()) {
            checks[table.entry] = &table.check;
        }
    }
    std::vector<FoundTable> found;
    std::vector<std::string> withoutProfile;
    for (std::size_t at = 0; at < check.entries.size(); ++at) {
        const CacheEntry& entry = check.entries[at];
        if (const std::optional<TableIdentity> identity = formats::TableIdentityOf(entry.source)) {
            found.push_back(FoundTable{.identity = *identity, .entry = at});
        } else if (IsWithoutProfile(entry)) {
            withoutProfile.push_back("  " + entry.source);
        }
    }
    // The files of the same profile and language, as the minimaps, stay in the order of the entries.
    std::ranges::stable_sort(found, {}, [](const FoundTable& table) { return TableOrder(table.identity); });

    std::uint64_t same = 0;
    std::uint64_t different = 0;
    std::uint64_t failed = 0;
    std::vector<std::string> foundLines;
    for (const FoundTable& table : found) {
        const formats::TableCheck* tableCheck = checks[table.entry];
        if (tableCheck == nullptr) {
            ++failed;
        } else if (tableCheck->warnings.empty()) {
            ++same;
        } else {
            ++different;
        }
        for (std::string& line : FoundTableLines(table, check.entries[table.entry], tableCheck)) {
            foundLines.push_back(std::move(line));
        }
    }
    std::vector<std::string> missing;
    for (const TableIdentity& identity : formats::TableIdentities()) {
        if (identity.profile == formats::TableProfile::Minimap ||
            std::ranges::any_of(
                found, [&identity](const FoundTable& table) { return table.identity == identity; })) {
            continue;
        }
        missing.push_back("  " + TableLabel(identity) + ": " + formats::TableIdentityPath(identity));
    }

    AddCountedList(text,
                   "The data tables, by profile and language: " + Number(same) +
                       " the same as their profiles, " + Number(different) + " with differences, " +
                       Number(failed) + " failed",
                   foundLines, withItems);
    AddCountedList(text,
                   "The profiles and languages without a file, the minimaps aside: " + Number(missing.size()),
                   missing, withItems);
    AddCountedList(text,
                   "The .bmd and .cws without a profile, the models aside: " + Number(withoutProfile.size()),
                   withoutProfile, withItems);
}

// The kinds of audio, in the order of the report, each with its name.
struct AudioKindName {
    AudioKind kind;
    std::string_view name;
};

constexpr std::array<AudioKindName, 7> kAudioKindNames{{
    {.kind = AudioKind::WavPcm, .name = "WAV of PCM"},
    {.kind = AudioKind::WavAdpcm, .name = "WAV of ADPCM"},
    {.kind = AudioKind::OtherWav, .name = "another WAV"},
    {.kind = AudioKind::Mp3, .name = "MP3"},
    {.kind = AudioKind::OggVorbis, .name = "Ogg Vorbis"},
    {.kind = AudioKind::OtherOgg, .name = "another Ogg"},
    {.kind = AudioKind::Unknown, .name = "not known"},
}};

// The value of a count of an entry, and nothing when the index keeps none with that name.
[[nodiscard]] std::optional<std::uint64_t> CountOf(const CacheEntry& entry, std::string_view name) {
    const auto found = std::ranges::find_if(
        entry.counts, [name](const nexum::assets::CacheCount& count) { return count.name == name; });
    return found == entry.counts.end() ? std::nullopt : std::optional(found->value);
}

// The kind of an identified audio file, and nothing when the index does not keep one that this Nexum knows.
[[nodiscard]] std::optional<AudioKind> AudioKindOfEntry(const CacheEntry& entry) {
    const std::optional<std::uint64_t> code = CountOf(entry, convert::kCountAudioKind);
    return code ? convert::AudioKindOfCode(*code) : std::nullopt;
}

// How many files have each value of a number of their headers, and how many have none.
template <typename Value>
struct FilesByValue {
    std::map<Value, std::uint64_t> known;
    std::uint64_t notKnown = 0;

    void Add(const std::optional<Value>& value) {
        if (value) {
            ++known[*value];
        } else {
            ++notKnown;
        }
    }

    // A line for each value, in order, with the name that `nameOf` gives it; and one for the files without a
    // value, when there are any.
    template <typename NameOf>
    [[nodiscard]] std::vector<std::string> Lines(NameOf nameOf) const {
        std::vector<std::string> lines;
        lines.reserve(known.size() + 1);
        for (const auto& [value, files] : known) {
            lines.push_back(nameOf(value) + ": " + Files(files));
        }
        if (notKnown > 0) {
            lines.push_back("not known: " + Files(notKnown));
        }
        return lines;
    }
};

// The version and the layer of the MPEG audio of an MP3.
using MpegVersionAndLayer = std::pair<std::uint64_t, std::uint64_t>;

[[nodiscard]] std::optional<MpegVersionAndLayer> MpegVersionAndLayerOf(const CacheEntry& entry) {
    const std::optional<std::uint64_t> version = CountOf(entry, convert::kCountAudioMpegVersion);
    const std::optional<std::uint64_t> layer = CountOf(entry, convert::kCountAudioMpegLayer);
    return version && layer ? std::optional(MpegVersionAndLayer(*version, *layer)) : std::nullopt;
}

// The audio files of one kind: how many, and how many with each number that only its format has: the bits per
// sample of a WAV, and the version and the layer of an MP3.
struct AudioFilesOfKind {
    std::uint64_t files = 0;
    FilesByValue<std::uint64_t> byBitsPerSample;
    FilesByValue<MpegVersionAndLayer> byMpeg;

    void Add(AudioKind kind, const CacheEntry& entry) {
        ++files;
        if (kind == AudioKind::WavPcm || kind == AudioKind::WavAdpcm || kind == AudioKind::OtherWav) {
            byBitsPerSample.Add(CountOf(entry, convert::kCountAudioBitsPerSample));
        } else if (kind == AudioKind::Mp3) {
            byMpeg.Add(MpegVersionAndLayerOf(entry));
        }
    }

    // The lines of those numbers, which come below the line of the kind.
    [[nodiscard]] std::vector<std::string> NumberLines() const {
        std::vector<std::string> lines = byBitsPerSample.Lines([](std::uint64_t bits) {
            return Number(bits) + (bits == 1 ? " bit per sample" : " bits per sample");
        });
        std::ranges::move(byMpeg.Lines([](const MpegVersionAndLayer& mpeg) {
            return "MPEG-" + Number(mpeg.first) + ", layer " + Number(mpeg.second);
        }),
                          std::back_inserter(lines));
        return lines;
    }
};

// The audio files of the entries, counted for the report. Every audio file counts once in `byChannels` and
// once in `bySampleRate`: one that has no such number, a failed one included, counts there as not known.
struct AudioFiles {
    std::map<AudioKind, AudioFilesOfKind> byKind;
    // The ones whose kind the index keeps.
    std::uint64_t checked = 0;
    // The ones that were not read.
    std::uint64_t failed = 0;
    // The other ones, which the identification never gives and only a previous index can keep, so that every
    // audio file counts.
    std::uint64_t withoutKind = 0;
    FilesByValue<std::uint64_t> byChannels;
    FilesByValue<std::uint64_t> bySampleRate;
    std::vector<std::string> warnings;

    void Add(const CacheEntry& entry) {
        if (entry.outcome == CacheOutcome::Failed) {
            ++failed;
        } else if (const std::optional<AudioKind> kind = AudioKindOfEntry(entry)) {
            ++checked;
            byKind[*kind].Add(*kind, entry);
        } else {
            ++withoutKind;
        }
        byChannels.Add(CountOf(entry, convert::kCountAudioChannels));
        bySampleRate.Add(CountOf(entry, convert::kCountAudioSampleRate));
        std::ranges::move(WarningLines(entry), std::back_inserter(warnings));
    }
};

void AddAudioKinds(std::string& text, const AudioFiles& audio) {
    AddLine(text, "The audio files, by kind:");
    for (const AudioKindName& kind : kAudioKindNames) {
        const auto found = audio.byKind.find(kind.kind);
        const AudioFilesOfKind files = found == audio.byKind.end() ? AudioFilesOfKind{} : found->second;
        AddLine(text, "  " + std::string(kind.name) + ": " + Files(files.files));
        for (const std::string& line : files.NumberLines()) {
            AddLine(text, "    " + line);
        }
    }
    std::string all = "  in all: " + Number(audio.checked) + " checked, " + Number(audio.failed) + " failed";
    if (audio.withoutKind > 0) {
        all += ", " + Number(audio.withoutKind) + " without a kind in the index";
    }
    AddLine(text, all);
}

// The part of the audio files (the plan of slice 7, "O relatório"): how many of each kind, with the bits per
// sample of each WAV and the version and the layer of each MP3; how many of each number of channels and of
// each sample rate; the warnings of each file, in the order of the files; and the hash of each folder with
// audio files (InstallationCheck::audioFolders).
void AddAudioFiles(std::string& text, const InstallationCheck& check) {
    AudioFiles audio;
    for (const CacheEntry& entry : check.entries) {
        if (IsAudioFile(entry)) {
            audio.Add(entry);
        }
    }
    std::vector<std::string> folders;
    folders.reserve(check.audioFolders.size());
    for (const app::AudioFolder& folder : check.audioFolders) {
        folders.push_back(folder.name + ": " +
                          (folder.hash ? nexum::core::ToString(*folder.hash)
                                       : "none, because an audio file of the folder was not read"));
    }

    AddAudioKinds(text, audio);
    AddList(text, "The audio files, by channels:", audio.byChannels.Lines([](std::uint64_t channels) {
        return Number(channels) + (channels == 1 ? " channel" : " channels");
    }));
    AddList(text, "The audio files, by sample rate:", audio.bySampleRate.Lines([](std::uint64_t rate) {
        return Number(rate) + " Hz";
    }));
    AddList(text, "The warnings of the audio files, by file:", audio.warnings);
    AddList(text, "The hash of each folder with audio files:", folders);
}

} // namespace

std::string SizeText(std::uint64_t bytes) {
    return Number(bytes) + " bytes (" + Number(bytes / kMebibyte) + "." +
           Number(bytes % kMebibyte * 10 / kMebibyte) + " MiB)";
}

std::string CheckSummary(const InstallationCheck& check) {
    std::string text;
    AddLine(text, "muimport check: " + FilesText(check));
    AddOutcomes(text, check);
    AddCounts(text, check);
    AddEnded(text, check);
    AddLine(text, WarningsText(check));
    AddHeights(text, check, nullptr);
    AddTables(text, check, false);
    AddAudioFiles(text, check);
    AddLine(text, "The cache would have " + SizeText(check.cacheSize) + ". Nothing was written.");
    return text;
}

std::string ImportSummary(const InstallationImport& imported) {
    const std::vector<bool> kept = KeptFlags(imported);
    std::string text;
    AddLine(text, "muimport import: " + FilesText(imported.check));
    AddOutcomes(text, imported.check);
    AddKept(text, imported);
    AddCounts(text, imported.check);
    AddEnded(text, imported.check);
    AddLine(text, WarningsText(imported.check) + " The whole report lists them.");
    AddHeights(text, imported.check, &kept);
    AddTables(text, imported.check, false);
    AddAudioFiles(text, imported.check);
    AddLine(text, "The cache has " + SizeText(imported.check.cacheSize) + ".");
    return text;
}

std::string ImportReport(const InstallationImport& imported) {
    const std::vector<bool> kept = KeptFlags(imported);
    std::string text;
    AddLine(text, "The report of muimport import, with the conversion version " +
                      Number(convert::kConversionVersion));
    AddLine(text, FilesText(imported.check));
    AddOutcomes(text, imported.check);
    AddKept(text, imported);
    AddCounts(text, imported.check);
    AddLine(text, WarningsText(imported.check));
    AddMessages(text, imported.check);
    AddNotOpened(text, imported.check);
    AddList(text, "Links and other entries not followed:", imported.check.notFollowed);
    AddList(text, "Results of the previous import removed:", imported.removed);
    AddHeights(text, imported.check, &kept);
    AddTables(text, imported.check, true);
    AddAudioFiles(text, imported.check);
    AddLine(text, "The cache has " + SizeText(imported.check.cacheSize) + ".");
    return text;
}

} // namespace muimport::report
