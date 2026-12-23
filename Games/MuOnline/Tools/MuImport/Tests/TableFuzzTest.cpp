// Fuzz target of the data tables of the original game (cmake/NexumFuzzing.cmake), [0007-CA-07] and
// [0007-CA-10]: any bytes, checked against each of the 31 profiles (TableCheck.hpp), give a check with its
// warnings, never a crash. The check keeps its promises: the size of the file; the quantities that the header
// of the profile keeps, at their places; the records that they tell; the size of the records only in the
// profiles with two of them; the stored checksum, from the 4 last bytes, and a warning exactly when it is not
// the computed one; the size and the counts of the movereq; and at most the warnings that the profile can
// give, each with its text. A file with no byte is not the same as any profile, and a file the same as its
// profile is no longer the same with one byte more at its end, or without its last byte. Some seeds hold the
// largest counts of a header (2,147,483,647 and 4,294,967,295), which libFuzzer, with its limit of memory,
// turns into a failure of a check that asks memory for them.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <string_view>
#include <vector>

#include "MuImport/Formats/Table/TableCheck.hpp"
#include "MuImport/Formats/Table/TableProfile.hpp"

namespace {

using muimport::formats::CheckTable;
using muimport::formats::TableCheck;
using muimport::formats::TableProfile;
using muimport::formats::TableQuantity;

// Every profile: the bytes alone do not say which table they came from.
constexpr std::array kProfiles{
    TableProfile::Gate,
    TableProfile::Filter,
    TableProfile::FilterName,
    TableProfile::ItemAddOption,
    TableProfile::ItemSetType,
    TableProfile::ItemSetOption,
    TableProfile::Mix,
    TableProfile::Pet,
    TableProfile::NpcDialogue,
    TableProfile::QuestProgress,
    TableProfile::QuestWords,
    TableProfile::Quest,
    TableProfile::Skill,
    TableProfile::SocketItem,
    TableProfile::MoveReq,
    TableProfile::JewelOfHarmonyOption,
    TableProfile::Slide,
    TableProfile::MasterSkillTreeData,
    TableProfile::MasterSkillTooltip,
    TableProfile::Minimap,
    TableProfile::Credit,
    TableProfile::CwScript,
    TableProfile::Item,
    TableProfile::BuffEffect,
    TableProfile::Dialog,
    TableProfile::Text,
    TableProfile::ServerList,
    TableProfile::MonsterSkill,
    TableProfile::ItemTooltip,
    TableProfile::ItemTooltipText,
    TableProfile::ItemLevelTooltip,
};
// As many as TableProfile has, from Gate, the first, to ItemLevelTooltip, the last.
static_assert(kProfiles.size() == static_cast<std::size_t>(TableProfile::ItemLevelTooltip) + 1);

// The profiles with a checksum in their 4 last bytes, in the table of the profiles of the plan of slice 7.
constexpr std::array kProfilesWithChecksum{
    TableProfile::Filter,
    TableProfile::FilterName,
    TableProfile::ItemSetType,
    TableProfile::ItemSetOption,
    TableProfile::Pet,
    TableProfile::Skill,
    TableProfile::MasterSkillTreeData,
    TableProfile::MasterSkillTooltip,
    TableProfile::Minimap,
    TableProfile::Item,
    TableProfile::BuffEffect,
    TableProfile::ItemTooltip,
    TableProfile::ItemTooltipText,
    TableProfile::ItemLevelTooltip,
};

constexpr std::size_t kStoredChecksumSize = 4;

// A header with one count, at the place that the description of CheckTable gives.
struct CountHeader {
    std::size_t size = 0;
    std::size_t countAt = 0;
    bool signedCount = false;
    std::string_view name;
};

constexpr CountHeader kMoveReqHeader{.size = 4, .countAt = 0, .signedCount = true, .name = "n"};
constexpr CountHeader kMonsterSkillHeader{.size = 4, .countAt = 0, .signedCount = true, .name = "N"};
constexpr CountHeader kBuffEffectHeader{.size = 4, .countAt = 0, .signedCount = false, .name = "N"};
// The movereq has always the same size, with places for 50 records, and its count says how many are used.
constexpr std::uint64_t kMoveReqSize = 4 + (std::uint64_t{50} * 84);
constexpr std::int64_t kMoveReqPlaces = 50;
// After the signature 43 57 53 00.
constexpr CountHeader kCwScriptHeader{.size = 8, .countAt = 4, .signedCount = false, .name = "n"};
// After the mark 47 54.
constexpr CountHeader kTextHeader{.size = 6, .countAt = 2, .signedCount = false, .name = "N"};

// The Mix: 14 counts (i32), encrypted by the continuous BUX.
constexpr std::size_t kMixCounts = 14;
constexpr std::size_t kMixHeaderSize = kMixCounts * 4;
constexpr std::array<std::string_view, kMixCounts> kMixCountNames{
    "count 1", "count 2", "count 3",  "count 4",  "count 5",  "count 6",  "count 7",
    "count 8", "count 9", "count 10", "count 11", "count 12", "count 13", "count 14"};

// The pet: a version, A and N (i32), in clear.
constexpr std::size_t kPetHeaderSize = 12;
constexpr std::size_t kPetAAt = 4;
constexpr std::size_t kPetNAt = 8;

// The smallest text of the QuestWords and the smallest group of the ServerList: their header and nothing
// more.
constexpr std::uint64_t kSmallestQuestWordsText = 6;
constexpr std::uint64_t kSmallestServerListGroup = 53;

// The most warnings a check gives: in the Mix, one for each count above its limit and one for the size; in
// the CWScript and in the Text, one for the bytes that start the file and one more; in the movereq, one for
// the count and one for the size; one in another profile.
[[nodiscard]] std::size_t MostWarnings(TableProfile profile) noexcept {
    switch (profile) {
    case TableProfile::Mix:
        return kMixCounts + 1;
    case TableProfile::CwScript:
    case TableProfile::Text:
    case TableProfile::MoveReq:
        return 2;
    default:
        return 1;
    }
}

// A broken promise stops the program, which libFuzzer and the test of the seeds report as a failure.
void Require(bool promise) {
    if (!promise) {
        std::abort();
    }
}

// The u32 at `at` of `bytes`, the lowest byte first.
[[nodiscard]] std::uint32_t U32At(std::span<const std::byte> bytes, std::size_t at) {
    std::uint32_t value = 0;
    for (std::size_t index = 4; index > 0; --index) {
        value = (value << 8U) | std::to_integer<std::uint32_t>(bytes[at + index - 1]);
    }
    return value;
}

[[nodiscard]] std::int64_t CountAt(std::span<const std::byte> bytes, std::size_t at, bool signedCount) {
    const std::uint32_t value = U32At(bytes, at);
    return signedCount ? std::int64_t{static_cast<std::int32_t>(value)} : std::int64_t{value};
}

// The BUX of the target, from the description: each byte by XOR with FC, CF and AB in turn, from the first.
void Decrypt(std::span<std::byte> bytes) {
    constexpr std::array<std::uint8_t, 3> kKey{0xFC, 0xCF, 0xAB};
    for (std::size_t index = 0; index < bytes.size(); ++index) {
        bytes[index] ^= static_cast<std::byte>(kKey[index % kKey.size()]);
    }
}

[[nodiscard]] std::vector<TableQuantity> OneCount(std::span<const std::byte> file,
                                                  const CountHeader& header) {
    if (file.size() < header.size) {
        return {};
    }
    return {{.name = header.name, .value = CountAt(file, header.countAt, header.signedCount)}};
}

// The quantities that the header of `profile` keeps in `file`, at the places that the description of
// CheckTable gives: none in a profile without them, and none when the file is shorter than the header.
[[nodiscard]] std::vector<TableQuantity> HeaderQuantities(std::span<const std::byte> file,
                                                          TableProfile profile) {
    switch (profile) {
    case TableProfile::Mix: {
        if (file.size() < kMixHeaderSize) {
            return {};
        }
        std::array<std::byte, kMixHeaderSize> header{};
        std::ranges::copy(file.first(kMixHeaderSize), header.begin());
        Decrypt(header);
        std::vector<TableQuantity> counts;
        counts.reserve(kMixCounts);
        for (std::size_t index = 0; index < kMixCounts; ++index) {
            counts.push_back({.name = kMixCountNames[index], .value = CountAt(header, index * 4, true)});
        }
        return counts;
    }
    case TableProfile::Pet:
        if (file.size() < kPetHeaderSize) {
            return {};
        }
        return {{.name = "A", .value = CountAt(file, kPetAAt, true)},
                {.name = "N", .value = CountAt(file, kPetNAt, true)}};
    case TableProfile::MoveReq:
        return OneCount(file, kMoveReqHeader);
    case TableProfile::MonsterSkill:
        return OneCount(file, kMonsterSkillHeader);
    case TableProfile::BuffEffect:
        return OneCount(file, kBuffEffectHeader);
    case TableProfile::CwScript:
        return OneCount(file, kCwScriptHeader);
    case TableProfile::Text:
        return OneCount(file, kTextHeader);
    default:
        return {};
    }
}

// The records of the check: in the QuestWords and in the ServerList, the whole texts or groups that the file
// holds; in the Mix, the sum of its counts that are not negative; in another profile with quantities, its
// last count, when it is not negative; nothing in a profile of fixed size.
void RequireRecords(const TableCheck& check, TableProfile profile) {
    if (profile == TableProfile::QuestWords || profile == TableProfile::ServerList) {
        const std::uint64_t smallest =
            profile == TableProfile::QuestWords ? kSmallestQuestWordsText : kSmallestServerListGroup;
        Require(check.records.has_value() && *check.records <= check.size / smallest);
        return;
    }
    if (check.quantities.empty()) {
        Require(!check.records.has_value());
        return;
    }
    if (profile == TableProfile::Mix) {
        std::uint64_t sum = 0;
        for (const TableQuantity& count : check.quantities) {
            sum += count.value > 0 ? static_cast<std::uint64_t>(count.value) : 0;
        }
        Require(check.records == sum);
        return;
    }
    const std::int64_t count = check.quantities.back().value;
    Require(count >= 0 ? check.records == static_cast<std::uint64_t>(count) : !check.records.has_value());
}

// The checksums: both or none, only in a profile with a checksum, and in a file the same as such a profile;
// the stored one is the u32 of the 4 last bytes, and it differs from the computed one exactly when the check
// gives a warning, which is then the only one.
void RequireChecksums(std::span<const std::byte> file, const TableCheck& check, TableProfile profile) {
    const bool withChecksum =
        std::ranges::find(kProfilesWithChecksum, profile) != kProfilesWithChecksum.end();
    Require(check.storedChecksum.has_value() == check.computedChecksum.has_value());
    Require(withChecksum || !check.storedChecksum.has_value());
    Require(!withChecksum || !check.warnings.empty() || check.storedChecksum.has_value());
    if (!check.storedChecksum) {
        return;
    }
    Require(file.size() >= kStoredChecksumSize &&
            *check.storedChecksum == U32At(file, file.size() - kStoredChecksumSize));
    Require(check.warnings.empty() == (*check.storedChecksum == *check.computedChecksum));
}

// The size of the records: only in the Skill and in the Item, with their checksum, in a file of that many
// records and the checksum.
void RequireRecordSize(const TableCheck& check, TableProfile profile) {
    const bool twoSizes = profile == TableProfile::Skill || profile == TableProfile::Item;
    Require(twoSizes ? check.recordSize.has_value() == check.storedChecksum.has_value()
                     : !check.recordSize.has_value());
    if (check.recordSize) {
        Require(*check.recordSize > 0 && (check.size - kStoredChecksumSize) % *check.recordSize == 0);
    }
}

// The movereq: a file is the same as its profile exactly when it has 4,204 bytes and a count from 1 to 50.
void RequireMoveReq(const TableCheck& check, TableProfile profile) {
    if (profile != TableProfile::MoveReq) {
        return;
    }
    const bool countInPlaces = !check.quantities.empty() && check.quantities.front().value >= 1 &&
                               check.quantities.front().value <= kMoveReqPlaces;
    Require(check.warnings.empty() == (check.size == kMoveReqSize && countInPlaces));
}

// A file the same as its profile has bytes, and is no longer the same with one byte more at its end, or
// without its last byte: the check is stricter than the original game.
void RequireStrictSize(std::span<const std::byte> file, TableProfile profile) {
    Require(!file.empty());
    std::vector<std::byte> longer(file.begin(), file.end());
    longer.push_back(std::byte{0});
    Require(!CheckTable(longer, profile).warnings.empty());
    Require(!CheckTable(file.first(file.size() - 1), profile).warnings.empty());
}

void CheckProfile(std::span<const std::byte> file, TableProfile profile) {
    const TableCheck check = CheckTable(file, profile);
    Require(check.size == file.size());
    Require(check.quantities == HeaderQuantities(file, profile));
    RequireRecords(check, profile);
    RequireChecksums(file, check, profile);
    RequireRecordSize(check, profile);
    RequireMoveReq(check, profile);
    Require(check.warnings.size() <= MostWarnings(profile));
    Require(std::ranges::none_of(check.warnings, [](const auto& warning) { return warning.empty(); }));
    if (check.warnings.empty()) {
        RequireStrictSize(file, profile);
    }
}

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const auto file = std::as_bytes(std::span<const std::uint8_t>(data, size));
    for (const TableProfile profile : kProfiles) {
        CheckProfile(file, profile);
    }
    return 0;
}
