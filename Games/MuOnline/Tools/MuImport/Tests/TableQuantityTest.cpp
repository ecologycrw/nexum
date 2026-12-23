// The check of the data tables with quantities against their profiles (CA-07 of slice 7), with the table of
// the profiles of the plan of slice 7, which comes from docs/specs/formatos/tabelas-de-dados.md of the
// knowledge center ("Visão geral", "Estrutura", "Formatos antigos" and "Leitura passo a passo") and its
// finding knowledge/formatos/2026-12-01-tabelas-de-dados.md (2.1, 2.3 and A.4): a file of each profile,
// written here, the same as its profile, with the sizes of the plan (65,000; 2,512; 4,204 and 288), each
// quantity out of its limits and each difference as a warning with its exact reason.
//
// The records and the texts are the bytes 0, 1, 2... going around after 255: the check does not read them.
// The encrypted header of the Mix of the plan (TableFiles.hpp), the stored checksums and the sizes in 64 bits
// were computed before the tests by an implementation of the BUX and of the checksum of its own, in Python,
// from the description alone; the other encrypted headers are written by the BUX of the test below, also from
// the description, and not by the one of muimport.
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <doctest/doctest.h>

#include "MuImport/Formats/Table/TableCheck.hpp"
#include "MuImport/Formats/Table/TableProfile.hpp"
#include "TableFiles.hpp"

namespace {

using Bytes = std::vector<std::byte>;
using muimport::formats::CheckTable;
using muimport::formats::TableCheck;
using muimport::formats::TableProfile;
using muimport::formats::TableProfileName;
using muimport::formats::TableQuantity;
using muimport::tests::kPlanPetChecksum;
using muimport::tests::PlanMixFile;
using muimport::tests::PlanPetFile;
using Quantities = std::vector<TableQuantity>;

constexpr std::int32_t kLargestI32 = std::numeric_limits<std::int32_t>::max();
constexpr std::int32_t kSmallestI32 = std::numeric_limits<std::int32_t>::min();
constexpr std::uint32_t kLargestU32 = std::numeric_limits<std::uint32_t>::max();

// 0, 1, 2... as many bytes as asked, going around after 255.
[[nodiscard]] Bytes Counting(std::size_t count) {
    Bytes bytes;
    bytes.reserve(count);
    for (std::size_t index = 0; index < count; ++index) {
        bytes.push_back(static_cast<std::byte>(index % 256));
    }
    return bytes;
}

void Append(Bytes& bytes, const Bytes& more) {
    bytes.insert(bytes.end(), more.begin(), more.end());
}

void AppendBytes(Bytes& bytes, std::initializer_list<std::uint8_t> values) {
    for (const std::uint8_t value : values) {
        bytes.push_back(static_cast<std::byte>(value));
    }
}

// An integer, the lowest byte first.
void AppendU32(Bytes& bytes, std::uint32_t value) {
    for (unsigned shift = 0; shift < 32U; shift += 8U) {
        bytes.push_back(static_cast<std::byte>((value >> shift) & 0xFFU));
    }
}

void AppendI32(Bytes& bytes, std::int32_t value) {
    AppendU32(bytes, static_cast<std::uint32_t>(value));
}

// The BUX of the test, from the description: each byte by XOR with FC, CF and AB in turn, from the first one.
[[nodiscard]] Bytes Encrypted(Bytes bytes) {
    constexpr std::array<std::uint8_t, 3> kKey{0xFC, 0xCF, 0xAB};
    for (std::size_t index = 0; index < bytes.size(); ++index) {
        bytes[index] ^= static_cast<std::byte>(kKey[index % kKey.size()]);
    }
    return bytes;
}

// The warnings of a check, one per line, so a failure shows them.
[[nodiscard]] std::string Lines(const std::vector<std::string>& warnings) {
    std::string lines;
    for (const std::string& warning : warnings) {
        lines += warning;
        lines += '\n';
    }
    return lines;
}

[[nodiscard]] std::string WarningsOf(const Bytes& file, TableProfile profile) {
    return Lines(CheckTable(file, profile).warnings);
}

// The 14 counts of the Mix of the plan, whose sum is 99.
constexpr std::array<std::int32_t, 14> kPlanMixCounts{80, 1, 1, 1, 2, 2, 1, 1, 4, 1, 1, 1, 2, 1};

[[nodiscard]] Quantities MixQuantities(const std::array<std::int32_t, 14>& counts) {
    static constexpr std::array<std::string_view, 14> kNames{
        "count 1", "count 2", "count 3",  "count 4",  "count 5",  "count 6",  "count 7",
        "count 8", "count 9", "count 10", "count 11", "count 12", "count 13", "count 14"};
    Quantities quantities;
    for (std::size_t index = 0; index < counts.size(); ++index) {
        quantities.push_back({.name = kNames[index], .value = counts[index]});
    }
    return quantities;
}

// A Mix whose header has `counts`, encrypted by the BUX of the test, and `recordBytes` bytes after it.
[[nodiscard]] Bytes MixFile(const std::array<std::int32_t, 14>& counts, std::size_t recordBytes) {
    Bytes header;
    for (const std::int32_t count : counts) {
        AppendI32(header, count);
    }
    Bytes file = Encrypted(header);
    Append(file, Counting(recordBytes));
    return file;
}

// A pet with the version 100, A, N, `recordBytes` bytes and, when given, the stored checksum.
[[nodiscard]] Bytes PetFile(std::int32_t places, std::int32_t count, std::size_t recordBytes,
                            std::optional<std::uint32_t> checksum) {
    Bytes file;
    AppendI32(file, 100);
    AppendI32(file, places);
    AppendI32(file, count);
    Append(file, Counting(recordBytes));
    if (checksum) {
        AppendU32(file, *checksum);
    }
    return file;
}

// A file whose first bytes are `start`, then the 32 bits of `count` and `recordBytes` bytes.
[[nodiscard]] Bytes CountedFile(std::initializer_list<std::uint8_t> start, std::uint32_t count,
                                std::size_t recordBytes) {
    Bytes file;
    AppendBytes(file, start);
    AppendU32(file, count);
    Append(file, Counting(recordBytes));
    return file;
}

// The bytes of the 50 places for records of the movereq, whatever its count.
constexpr std::size_t kMoveReqPlaces = std::size_t{50} * 84;

[[nodiscard]] Bytes MoveReqFile(std::int32_t count, std::size_t recordBytes) {
    return CountedFile({}, static_cast<std::uint32_t>(count), recordBytes);
}

[[nodiscard]] Bytes MonsterSkillFile(std::int32_t count, std::size_t recordBytes) {
    return CountedFile({}, static_cast<std::uint32_t>(count), recordBytes);
}

[[nodiscard]] Bytes CwScriptFile(std::uint32_t count, std::size_t recordBytes) {
    return CountedFile({0x43, 0x57, 0x53, 0x00}, count, recordBytes);
}

// The checksum of the 158 records of 158 counting bytes of the BuffEffect, with the key 0xE2F1.
constexpr std::uint32_t kBuffEffectChecksum = 0x47AA9693U;

// A BuffEffect of N = 158, the count of the files of the history in the finding: 4 + 158 × 158 + 4 = 24,972
// bytes.
[[nodiscard]] Bytes BuffEffect(std::uint32_t checksum) {
    Bytes file = CountedFile({}, 158, std::size_t{158} * 158);
    AppendU32(file, checksum);
    return file;
}

// A text of the Text: its key, its size and its counting bytes.
void AppendText(Bytes& file, std::uint32_t key, std::uint32_t size) {
    AppendU32(file, key);
    AppendU32(file, size);
    Append(file, Counting(size));
}

// A Text with the mark, the count N and the texts of the keys 0, 1 and 2, of 5, 0 and 3 bytes: 38 bytes.
[[nodiscard]] Bytes TextFile(std::uint32_t count) {
    Bytes file;
    AppendBytes(file, {0x47, 0x54});
    AppendU32(file, count);
    AppendText(file, 0, 5);
    AppendText(file, 1, 0);
    AppendText(file, 2, 3);
    return file;
}

// The headers of texts of the QuestWords, each one encrypted from its first byte, from the script in Python:
// (index 1, size 145), (2, 0), (3, 1024), (4, 1025) and (5, -1).
void AppendQuestWordsHeader(Bytes& file, int which) {
    switch (which) {
    case 1:
        AppendBytes(file, {0xFD, 0xCF, 0xAB, 0xFC, 0x5E, 0xAB});
        break;
    case 2:
        AppendBytes(file, {0xFE, 0xCF, 0xAB, 0xFC, 0xCF, 0xAB});
        break;
    case 3:
        AppendBytes(file, {0xFF, 0xCF, 0xAB, 0xFC, 0xCF, 0xAF});
        break;
    case 4:
        AppendBytes(file, {0xF8, 0xCF, 0xAB, 0xFC, 0xCE, 0xAF});
        break;
    default:
        AppendBytes(file, {0xF9, 0xCF, 0xAB, 0xFC, 0x30, 0x54});
        break;
    }
}

// The QuestWords of the texts of the sizes 145, 0 and 1024, the smallest and the largest of the profile:
// 6 + 145 + 6 + 6 + 1024 = 1,187 bytes.
[[nodiscard]] Bytes QuestWords() {
    Bytes file;
    AppendQuestWordsHeader(file, 1);
    Append(file, Counting(145));
    AppendQuestWordsHeader(file, 2);
    AppendQuestWordsHeader(file, 3);
    Append(file, Counting(1'024));
    return file;
}

// A group of the ServerList, encrypted by the BUX of the test from its first byte: the index, zeros and the
// size of its description (i16) at its byte 51; then the counting bytes of the description.
void AppendServerGroup(Bytes& file, std::uint8_t index, std::int16_t descriptionSize,
                       std::size_t descriptionBytes) {
    Bytes group(53, std::byte{0});
    group[0] = static_cast<std::byte>(index);
    const auto size = static_cast<std::uint16_t>(descriptionSize);
    group[51] = static_cast<std::byte>(size & 0xFFU);
    group[52] = static_cast<std::byte>(size >> 8U);
    Append(file, Encrypted(group));
    Append(file, Counting(descriptionBytes));
}

// The ServerList of the history in the finding: 3 groups, each with a description of 2 bytes, 165 bytes.
[[nodiscard]] Bytes ServerList() {
    Bytes file;
    for (std::uint8_t index = 0; index < 3; ++index) {
        AppendServerGroup(file, index, 2, 2);
    }
    return file;
}

struct SameFile {
    TableProfile profile;
    Bytes file;
    std::uint64_t size;
    std::uint64_t records;
    Quantities quantities;
    std::optional<std::uint32_t> checksum;
};

TEST_CASE(
    "[0007-CA-07] a file of each profile with quantities, written by the test, is the same as its profile") {
    const std::vector<SameFile> files{
        {TableProfile::Mix, PlanMixFile(), 65'000, 99, MixQuantities(kPlanMixCounts), std::nullopt},
        {TableProfile::Pet,
         PlanPetFile(),
         2'512,
         6,
         {{.name = "A", .value = 50}, {.name = "N", .value = 6}},
         kPlanPetChecksum},
        // No record: the checksum of no byte is the key times 512.
        {TableProfile::Pet,
         PetFile(0, 0, 0, 0x00FE3A00U),
         16,
         0,
         {{.name = "A", .value = 0}, {.name = "N", .value = 0}},
         0x00FE3A00U},
        {TableProfile::MoveReq,
         MoveReqFile(50, kMoveReqPlaces),
         4'204,
         50,
         {{.name = "n", .value = 50}},
         std::nullopt},
        // The count of the files that the knowledge center measured: 13 of the 50 places are not used.
        {TableProfile::MoveReq,
         MoveReqFile(37, kMoveReqPlaces),
         4'204,
         37,
         {{.name = "n", .value = 37}},
         std::nullopt},
        {TableProfile::MoveReq,
         MoveReqFile(1, kMoveReqPlaces),
         4'204,
         1,
         {{.name = "n", .value = 1}},
         std::nullopt},
        {TableProfile::CwScript,
         CwScriptFile(10, std::size_t{10} * 28),
         288,
         10,
         {{.name = "n", .value = 10}},
         std::nullopt},
        {TableProfile::BuffEffect,
         BuffEffect(kBuffEffectChecksum),
         24'972,
         158,
         {{.name = "N", .value = 158}},
         kBuffEffectChecksum},
        {TableProfile::MonsterSkill,
         MonsterSkillFile(56, std::size_t{56} * 48),
         2'692,
         56,
         {{.name = "N", .value = 56}},
         std::nullopt},
        {TableProfile::Text, TextFile(3), 38, 3, {{.name = "N", .value = 3}}, std::nullopt},
        {TableProfile::QuestWords, QuestWords(), 1'187, 3, {}, std::nullopt},
        {TableProfile::ServerList, ServerList(), 165, 3, {}, std::nullopt},
    };
    for (const SameFile& expected : files) {
        CAPTURE(TableProfileName(expected.profile));
        CAPTURE(expected.size);
        const TableCheck check = CheckTable(expected.file, expected.profile);
        CHECK(Lines(check.warnings) == "");
        CHECK(check.size == expected.size);
        CHECK(check.records == expected.records);
        CHECK(check.quantities == expected.quantities);
        CHECK(check.storedChecksum == expected.checksum);
        CHECK(check.computedChecksum == expected.checksum);
        CHECK_FALSE(check.recordSize.has_value());
    }
}

TEST_CASE("[0007-CA-07] a count of the Mix above 1000 gives a warning, and 1000 does not") {
    std::array<std::int32_t, 14> counts{};
    counts[0] = 1'000;
    const TableCheck largest = CheckTable(MixFile(counts, std::size_t{1'000} * 656), TableProfile::Mix);
    CHECK(Lines(largest.warnings) == "");
    CHECK(largest.records == 1'000U);

    counts[0] = 0;
    counts[2] = 1'001;
    const TableCheck above = CheckTable(MixFile(counts, std::size_t{1'001} * 656), TableProfile::Mix);
    CHECK(Lines(above.warnings) ==
          "the count 3 of the header is 1001, and the profile Mix has at most 1000\n");
    CHECK(above.records == 1'001U);
    CHECK(above.quantities == MixQuantities(counts));
}

TEST_CASE("[0007-CA-07] a negative count of the Mix adds no record") {
    std::array<std::int32_t, 14> counts{};
    counts[0] = -1;
    counts[1] = 2;
    counts[13] = kSmallestI32;
    const TableCheck check = CheckTable(MixFile(counts, std::size_t{2} * 656), TableProfile::Mix);
    CHECK(Lines(check.warnings) == "");
    CHECK(check.size == 1'368);
    CHECK(check.records == 2U);
    CHECK(check.quantities == MixQuantities(counts));
}

TEST_CASE("[0007-CA-07] the largest counts of the Mix are added and multiplied in 64 bits") {
    std::array<std::int32_t, 14> counts{};
    counts.fill(kLargestI32);
    const TableCheck check = CheckTable(MixFile(counts, 0), TableProfile::Mix);
    std::string expected;
    for (int index = 1; index <= 14; ++index) {
        expected += "the count " + std::to_string(index) +
                    " of the header is 2147483647, and the profile Mix has at most 1000\n";
    }
    expected +=
        "the file has 56 bytes, and the profile Mix, with the counts of its header, has 19722489814104\n";
    CHECK(Lines(check.warnings) == expected);
    CHECK(check.records == std::uint64_t{14} * 2'147'483'647U);
}

TEST_CASE(
    "[0007-CA-07] a file of a profile with quantities and of another size gives a warning with both sizes") {
    Bytes mix = PlanMixFile();
    mix.push_back(std::byte{0});
    CHECK(WarningsOf(mix, TableProfile::Mix) ==
          "the file has 65001 bytes, and the profile Mix, with the counts of its header, has 65000\n");

    Bytes pet = PlanPetFile();
    pet.push_back(std::byte{0});
    const TableCheck petCheck = CheckTable(pet, TableProfile::Pet);
    CHECK(Lines(petCheck.warnings) == "the file has 2513 bytes, and the profile pet, with the counts of its "
                                      "header, has 2512, so its checksum is not checked\n");
    CHECK(petCheck.records == 6U);
    CHECK_FALSE(petCheck.storedChecksum.has_value());
    CHECK_FALSE(petCheck.computedChecksum.has_value());

    CHECK(WarningsOf(CwScriptFile(10, std::size_t{10} * 28 + 1), TableProfile::CwScript) ==
          "the file has 289 bytes, and the profile CWScript, with the counts of its header, has 288\n");
    Bytes buffEffect = BuffEffect(kBuffEffectChecksum);
    buffEffect.pop_back();
    CHECK(
        WarningsOf(buffEffect, TableProfile::BuffEffect) ==
        "the file has 24971 bytes, and the profile BuffEffect, with the counts of its header, has 24972, so "
        "its checksum is not checked\n");
    CHECK(WarningsOf(MonsterSkillFile(56, std::size_t{56} * 48 + 48), TableProfile::MonsterSkill) ==
          "the file has 2740 bytes, and the profile MonsterSkill, with the counts of its header, has 2692\n");
}

TEST_CASE("[0007-CA-07] a negative count of the pet or of the MonsterSkill gives a warning") {
    const TableCheck placesBelow =
        CheckTable(PetFile(-1, 6, std::size_t{6} * 416, kPlanPetChecksum), TableProfile::Pet);
    CHECK(Lines(placesBelow.warnings) ==
          "the header has A = -1 and N = 6, and the profile pet has no negative "
          "count, so its size and its checksum are not checked\n");
    CHECK(placesBelow.records == 6U);
    CHECK_FALSE(placesBelow.storedChecksum.has_value());

    const TableCheck countBelow =
        CheckTable(PetFile(50, -1, std::size_t{6} * 416, kPlanPetChecksum), TableProfile::Pet);
    CHECK(Lines(countBelow.warnings) ==
          "the header has A = 50 and N = -1, and the profile pet has no negative "
          "count, so its size and its checksum are not checked\n");
    CHECK_FALSE(countBelow.records.has_value());
    CHECK(countBelow.quantities == Quantities{{.name = "A", .value = 50}, {.name = "N", .value = -1}});

    CHECK(WarningsOf(PetFile(kSmallestI32, kSmallestI32, 0, std::nullopt), TableProfile::Pet) ==
          "the header has A = -2147483648 and N = -2147483648, and the profile pet has no negative count, so "
          "its "
          "size and its checksum are not checked\n");

    CHECK(WarningsOf(MonsterSkillFile(-56, std::size_t{56} * 48), TableProfile::MonsterSkill) ==
          "the header has N = -56, and the profile MonsterSkill has no negative count, so its size is not "
          "checked\n");
}

TEST_CASE("[0007-CA-07] the movereq has always 4204 bytes, whatever its count") {
    CHECK(WarningsOf(MoveReqFile(50, kMoveReqPlaces - 1), TableProfile::MoveReq) ==
          "the file has 4203 bytes, and the profile movereq has 4204\n");
    CHECK(WarningsOf(MoveReqFile(50, kMoveReqPlaces + 1), TableProfile::MoveReq) ==
          "the file has 4205 bytes, and the profile movereq has 4204\n");
    // Without the places that are not used, the original game reads the same records, and the size is not the
    // one of the profile.
    const TableCheck onlyRecords = CheckTable(MoveReqFile(37, std::size_t{37} * 84), TableProfile::MoveReq);
    CHECK(Lines(onlyRecords.warnings) == "the file has 3112 bytes, and the profile movereq has 4204\n");
    CHECK(onlyRecords.records == 37U);
}

TEST_CASE(
    "[0007-CA-07] a count of the movereq out of 0 to 50 gives a warning, and the size is still checked") {
    const TableCheck above = CheckTable(MoveReqFile(51, kMoveReqPlaces), TableProfile::MoveReq);
    CHECK(Lines(above.warnings) ==
          "the header has n = 51, and the profile movereq has the counts from 0 to 50\n");
    CHECK(above.records == 51U);
    CHECK(above.quantities == Quantities{{.name = "n", .value = 51}});

    const TableCheck below = CheckTable(MoveReqFile(-1, kMoveReqPlaces), TableProfile::MoveReq);
    CHECK(Lines(below.warnings) ==
          "the header has n = -1, and the profile movereq has the counts from 0 to 50\n");
    CHECK_FALSE(below.records.has_value());
    CHECK(below.quantities == Quantities{{.name = "n", .value = -1}});

    // A file long enough for its 51 records is not the one of the profile either.
    CHECK(WarningsOf(MoveReqFile(51, std::size_t{51} * 84), TableProfile::MoveReq) ==
          "the header has n = 51, and the profile movereq has the counts from 0 to 50\n"
          "the file has 4288 bytes, and the profile movereq has 4204\n");
    CHECK(WarningsOf(MoveReqFile(kLargestI32, 0), TableProfile::MoveReq) ==
          "the header has n = 2147483647, and the profile movereq has the counts from 0 to 50\n"
          "the file has 4 bytes, and the profile movereq has 4204\n");
    CHECK(WarningsOf(MoveReqFile(kSmallestI32, 0), TableProfile::MoveReq) ==
          "the header has n = -2147483648, and the profile movereq has the counts from 0 to 50\n"
          "the file has 4 bytes, and the profile movereq has 4204\n");
}

TEST_CASE("[0007-CA-07] a movereq with no record gives a warning, and the size is still checked") {
    const TableCheck none = CheckTable(MoveReqFile(0, kMoveReqPlaces), TableProfile::MoveReq);
    CHECK(Lines(none.warnings) == "the header has n = 0, so the movereq has no record\n");
    CHECK(none.records == 0U);
    CHECK(none.quantities == Quantities{{.name = "n", .value = 0}});

    CHECK(WarningsOf(MoveReqFile(0, 0), TableProfile::MoveReq) ==
          "the header has n = 0, so the movereq has no record\n"
          "the file has 4 bytes, and the profile movereq has 4204\n");
}

TEST_CASE("[0007-CA-07] the largest counts are compared with the size of the file in 64 bits") {
    CHECK(WarningsOf(MonsterSkillFile(kLargestI32, 0), TableProfile::MonsterSkill) ==
          "the file has 4 bytes, and the profile MonsterSkill, with the counts of its header, has "
          "103079215060\n");
    CHECK(
        WarningsOf(CwScriptFile(kLargestU32, 0), TableProfile::CwScript) ==
        "the file has 8 bytes, and the profile CWScript, with the counts of its header, has 120259084268\n");
    const TableCheck buffEffect = CheckTable(CountedFile({}, kLargestU32, 0), TableProfile::BuffEffect);
    CHECK(Lines(buffEffect.warnings) ==
          "the file has 4 bytes, and the profile BuffEffect, with the counts of its "
          "header, has 678604832618, so its checksum is not checked\n");
    CHECK(buffEffect.records == kLargestU32);
    CHECK(
        WarningsOf(PetFile(kLargestI32, 1, 0, std::nullopt), TableProfile::Pet) ==
        "the file has 12 bytes, and the profile pet, with the counts of its header, has 17179869208, so its "
        "checksum is not checked\n");
    // 12 + (2^31 − 1) × (16 + 8 × (2^31 − 1)) + 4 does not fit in 64 bits.
    CHECK(WarningsOf(PetFile(kLargestI32, kLargestI32, 0, std::nullopt), TableProfile::Pet) ==
          "the file has 12 bytes, and the profile pet, with the counts of its header, has more than "
          "18446744073709551615, so its checksum is not checked\n");
}

TEST_CASE("[0007-CA-07] a file shorter than the header of its profile gives a warning with both sizes") {
    Bytes cutMix = PlanMixFile();
    cutMix.resize(55);
    const TableCheck mix = CheckTable(cutMix, TableProfile::Mix);
    CHECK(Lines(mix.warnings) == "the file has 55 bytes, and the header of the profile Mix has 56\n");
    CHECK(mix.quantities.empty());
    CHECK_FALSE(mix.records.has_value());

    CHECK(
        WarningsOf(Counting(11), TableProfile::Pet) ==
        "the file has 11 bytes, and the header of the profile pet has 12, so its checksum is not checked\n");
    CHECK(WarningsOf(Counting(3), TableProfile::MoveReq) ==
          "the file has 3 bytes, and the header of the profile movereq has 4\n");
    CHECK(WarningsOf(Counting(7), TableProfile::CwScript) ==
          "the file has 7 bytes, and the header of the profile CWScript has 8\n");
    CHECK(WarningsOf(Counting(1), TableProfile::BuffEffect) ==
          "the file has 1 byte, and the header of the profile BuffEffect has 4, so its checksum is not "
          "checked\n");
    CHECK(WarningsOf({}, TableProfile::MonsterSkill) ==
          "the file has 0 bytes, and the header of the profile MonsterSkill has 4\n");
    const TableCheck text = CheckTable(Counting(5), TableProfile::Text);
    CHECK(Lines(text.warnings) == "the file has 5 bytes, and the header of the profile Text has 6\n");
    CHECK(text.quantities.empty());
    CHECK_FALSE(text.records.has_value());
}

TEST_CASE("[0007-CA-07] the checksum of the pet and of the BuffEffect covers the records, not the header") {
    // Another version: the header is out of the checksum.
    Bytes version = PlanPetFile();
    version[0] = std::byte{0};
    CHECK(WarningsOf(version, TableProfile::Pet) == "");

    Bytes record = PlanPetFile();
    record[12 + 100] = std::byte{0xFF};
    const TableCheck pet = CheckTable(record, TableProfile::Pet);
    CHECK(Lines(pet.warnings) ==
          "the checksum stored in the 4 last bytes is 0x9219A107, and the one computed "
          "with the key 0x7F1D is 0xB279FF96\n");
    CHECK(pet.storedChecksum == kPlanPetChecksum);
    CHECK(pet.computedChecksum == 0xB279FF96U);

    CHECK(
        WarningsOf(BuffEffect(kBuffEffectChecksum + 1), TableProfile::BuffEffect) ==
        "the checksum stored in the 4 last bytes is 0x47AA9694, and the one computed with the key 0xE2F1 is "
        "0x47AA9693\n");
}

TEST_CASE("[0007-CA-07] a CWScript without its signature gives a warning, and its count is still checked") {
    Bytes file = CwScriptFile(10, std::size_t{10} * 28);
    file[3] = std::byte{0x01};
    const TableCheck check = CheckTable(file, TableProfile::CwScript);
    CHECK(Lines(check.warnings) ==
          "the file starts with 43 57 53 01, and the profile CWScript starts with 43 57 "
          "53 00\n");
    CHECK(check.records == 10U);

    file.push_back(std::byte{0});
    file[0] = std::byte{0xAB};
    CHECK(WarningsOf(file, TableProfile::CwScript) ==
          "the file starts with AB 57 53 01, and the profile CWScript starts with 43 57 53 00\n"
          "the file has 289 bytes, and the profile CWScript, with the counts of its header, has 288\n");
}

TEST_CASE("[0007-CA-07] the mark and the texts of the Text are checked against the end of the file") {
    Bytes mark = TextFile(3);
    mark[1] = std::byte{0x55};
    CHECK(WarningsOf(mark, TableProfile::Text) ==
          "the file starts with 47 55, and the profile Text starts with 47 54\n");

    const TableCheck more = CheckTable(TextFile(4), TableProfile::Text);
    CHECK(Lines(more.warnings) == "the file ends after 3 of the 4 texts that its header tells\n");
    CHECK(more.records == 4U);

    Bytes cut = TextFile(4);
    AppendBytes(cut, {0, 0, 0});
    CHECK(WarningsOf(cut, TableProfile::Text) ==
          "the file ends after 3 of the 4 texts that its header tells, and "
          "3 bytes remain, fewer than the 8 of the header of a text\n");

    CHECK(WarningsOf(TextFile(2), TableProfile::Text) ==
          "11 bytes remain after the 2 texts that its header tells\n");

    Bytes oneByteMore;
    AppendBytes(oneByteMore, {0x47, 0x54});
    AppendU32(oneByteMore, 0);
    oneByteMore.push_back(std::byte{0});
    CHECK(WarningsOf(oneByteMore, TableProfile::Text) ==
          "1 byte remains after the 0 texts that its header tells\n");

    Bytes none;
    AppendBytes(none, {0x47, 0x54});
    AppendU32(none, 1);
    CHECK(WarningsOf(none, TableProfile::Text) ==
          "the file ends after 0 of the 1 text that its header tells\n");

    Bytes largest;
    AppendBytes(largest, {0x47, 0x54});
    AppendU32(largest, kLargestU32);
    const TableCheck largestCheck = CheckTable(largest, TableProfile::Text);
    CHECK(Lines(largestCheck.warnings) ==
          "the file ends after 0 of the 4294967295 texts that its header tells\n");
    CHECK(largestCheck.records == kLargestU32);
}

TEST_CASE("[0007-CA-07] a text of the Text longer than the bytes that remain gives a warning") {
    Bytes file;
    AppendBytes(file, {0x47, 0x54});
    AppendU32(file, 1);
    AppendU32(file, 0);
    AppendU32(file, 100);
    Append(file, Counting(5));
    CHECK(WarningsOf(file, TableProfile::Text) ==
          "the text at byte 6 has the size 100, and 5 bytes remain after its header\n");

    Bytes largest;
    AppendBytes(largest, {0x47, 0x54});
    AppendU32(largest, 1);
    AppendU32(largest, 0);
    AppendU32(largest, kLargestU32);
    CHECK(WarningsOf(largest, TableProfile::Text) ==
          "the text at byte 6 has the size 4294967295, and 0 bytes remain after its header\n");
}

TEST_CASE("[0007-CA-07] each size of a text of the QuestWords goes from 0 to 1024 and stays in the file") {
    Bytes above;
    AppendQuestWordsHeader(above, 4);
    Append(above, Counting(1'025));
    const TableCheck aboveCheck = CheckTable(above, TableProfile::QuestWords);
    CHECK(Lines(aboveCheck.warnings) ==
          "the text at byte 0 has the size 1025, and the profile QuestWords has the sizes from 0 to 1024\n");
    CHECK(aboveCheck.records == 0U);

    Bytes below = QuestWords();
    AppendQuestWordsHeader(below, 5);
    const TableCheck belowCheck = CheckTable(below, TableProfile::QuestWords);
    CHECK(Lines(belowCheck.warnings) ==
          "the text at byte 1187 has the size -1, and the profile QuestWords has the sizes from 0 to 1024\n");
    CHECK(belowCheck.records == 3U);

    Bytes longer;
    AppendQuestWordsHeader(longer, 1);
    Append(longer, Counting(144));
    CHECK(WarningsOf(longer, TableProfile::QuestWords) ==
          "the text at byte 0 has the size 145, and 144 bytes remain after its header\n");
}

TEST_CASE("[0007-CA-07] a header of a text of the QuestWords cut at the end gives a warning") {
    Bytes cut = QuestWords();
    AppendBytes(cut, {0xFD, 0xCF, 0xAB});
    const TableCheck check = CheckTable(cut, TableProfile::QuestWords);
    CHECK(Lines(check.warnings) ==
          "at byte 1187, 3 bytes remain, fewer than the 6 of the header of a text\n");
    CHECK(check.records == 3U);

    CHECK(WarningsOf(Counting(1), TableProfile::QuestWords) ==
          "at byte 0, 1 byte remains, fewer than the 6 of the header of a text\n");
}

TEST_CASE(
    "[0007-CA-07] a file with no byte, as a copy that was cut leaves it, is not the same as any profile") {
    const TableCheck texts = CheckTable({}, TableProfile::QuestWords);
    CHECK(Lines(texts.warnings) == "the file has 0 bytes, and the profile QuestWords has at least 1 text\n");
    CHECK(texts.records == 0U);

    const TableCheck groups = CheckTable({}, TableProfile::ServerList);
    CHECK(Lines(groups.warnings) ==
          "the file has 0 bytes, and the profile ServerList has at least 1 group\n");
    CHECK(groups.records == 0U);

    for (const muimport::formats::TableIdentity& identity : muimport::formats::TableIdentities()) {
        CAPTURE(TableProfileName(identity.profile));
        CHECK(CheckTable({}, identity.profile).warnings.size() == 1);
    }
}

TEST_CASE("[0007-CA-07] each group of the ServerList and its description stay in the file") {
    Bytes cut = ServerList();
    Append(cut, Counting(20));
    const TableCheck cutCheck = CheckTable(cut, TableProfile::ServerList);
    CHECK(Lines(cutCheck.warnings) == "at byte 165, 20 bytes remain, fewer than the 53 of a group\n");
    CHECK(cutCheck.records == 3U);

    Bytes negative = ServerList();
    AppendServerGroup(negative, 3, -2, 2);
    CHECK(WarningsOf(negative, TableProfile::ServerList) ==
          "the group at byte 165 gives its description the size -2, and 2 bytes remain after the group\n");

    Bytes longer;
    AppendServerGroup(longer, 0, 2, 1);
    const TableCheck longerCheck = CheckTable(longer, TableProfile::ServerList);
    CHECK(Lines(longerCheck.warnings) ==
          "the group at byte 0 gives its description the size 2, and 1 byte remains after the group\n");
    CHECK(longerCheck.records == 0U);

    Bytes noDescription;
    AppendServerGroup(noDescription, 0, 0, 0);
    const TableCheck noDescriptionCheck = CheckTable(noDescription, TableProfile::ServerList);
    CHECK(Lines(noDescriptionCheck.warnings) == "");
    CHECK(noDescriptionCheck.records == 1U);
}

} // namespace
