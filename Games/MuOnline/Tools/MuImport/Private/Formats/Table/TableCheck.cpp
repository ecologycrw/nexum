// The check of the data tables of the original game against their profiles, with the sizes, the quantities
// and the keys of the checksums of the knowledge center (docs/specs/formatos/tabelas-de-dados.md, "Visão
// geral", "Estrutura", "Formatos antigos" and "Leitura passo a passo", and the finding
// knowledge/formatos/2026-12-01-tabelas-de-dados.md, 2.1, 2.3 and A.4, in the table of the profiles of the
// plan of slice 7).

#include "MuImport/Formats/Table/TableCheck.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "MuImport/Formats/Table/Bux.hpp"
#include "MuImport/Formats/Table/TableChecksum.hpp"
#include "MuImport/Formats/Table/TableProfile.hpp"
#include "Nexum/Core/Assert.hpp"
#include "Nexum/Core/ByteReader.hpp"

namespace muimport::formats {

namespace {

// A size of the file of a profile.
struct FixedSize {
    std::uint64_t bytes = 0;
    // In a profile with two sizes, the size of the records that this size of the file tells; 0 in a profile
    // with one size.
    std::uint32_t recordSize = 0;
};

struct FixedProfile {
    TableProfile profile = TableProfile::Gate;
    FixedSize size;
    // The second size of a profile whose records have two sizes.
    std::optional<FixedSize> otherSize = std::nullopt;
    // The key of the checksum of the profile, in the 4 last bytes, over every byte before them.
    std::optional<std::uint32_t> checksumKey = std::nullopt;
    // The key of the Filter, which the knowledge center found by trying every key, and which does not come
    // from the code of the game.
    bool keyFoundByTrying = false;
};

// The bytes of the checksum stored at the end of a table.
constexpr std::size_t kStoredChecksumSize = 4;

constexpr std::array<FixedProfile, 22> kFixedProfiles{{
    // 512 records of 14 bytes.
    {.profile = TableProfile::Gate, .size = {.bytes = std::uint64_t{512} * 14}},
    {.profile = TableProfile::Filter,
     .size = {.bytes = 20'004},
     .checksumKey = 0x3E7DU,
     .keyFoundByTrying = true},
    {.profile = TableProfile::FilterName, .size = {.bytes = 10'004}, .checksumKey = 0x2BC1U},
    {.profile = TableProfile::ItemAddOption, .size = {.bytes = 131'072}},
    {.profile = TableProfile::ItemSetType, .size = {.bytes = 32'772}, .checksumKey = 0xE5F1U},
    {.profile = TableProfile::ItemSetOption, .size = {.bytes = 7'044}, .checksumKey = 0xA2F1U},
    // 58 records of 88 bytes.
    {.profile = TableProfile::NpcDialogue, .size = {.bytes = std::uint64_t{58} * 88}},
    // 915 records of 41 bytes.
    {.profile = TableProfile::QuestProgress, .size = {.bytes = std::uint64_t{915} * 41}},
    // 200 records of 744 bytes.
    {.profile = TableProfile::Quest, .size = {.bytes = std::uint64_t{200} * 744}},
    // 650 records of 88 or of 108 bytes, and the checksum.
    {.profile = TableProfile::Skill,
     .size = {.bytes = (std::uint64_t{650} * 88) + kStoredChecksumSize, .recordSize = 88},
     .otherSize = FixedSize{.bytes = (std::uint64_t{650} * 108) + kStoredChecksumSize, .recordSize = 108},
     .checksumKey = 0x5A18U},
    {.profile = TableProfile::SocketItem, .size = {.bytes = 15'600}},
    {.profile = TableProfile::JewelOfHarmonyOption, .size = {.bytes = 5'400}},
    {.profile = TableProfile::Slide, .size = {.bytes = 41'008}},
    {.profile = TableProfile::MasterSkillTreeData, .size = {.bytes = 12'292}, .checksumKey = 0x2BC1U},
    {.profile = TableProfile::MasterSkillTooltip, .size = {.bytes = 315'396}, .checksumKey = 0x2BC1U},
    {.profile = TableProfile::Minimap, .size = {.bytes = 11'649}, .checksumKey = 0x2BC1U},
    {.profile = TableProfile::Credit, .size = {.bytes = 13'200}},
    // Records of 84 or of 104 bytes, and the checksum.
    {.profile = TableProfile::Item,
     .size = {.bytes = 688'132, .recordSize = 84},
     .otherSize = FixedSize{.bytes = 851'972, .recordSize = 104},
     .checksumKey = 0xE2F1U},
    {.profile = TableProfile::Dialog, .size = {.bytes = 204'800}},
    {.profile = TableProfile::ItemTooltip, .size = {.bytes = 1'015'812}, .checksumKey = 0xE2F1U},
    {.profile = TableProfile::ItemTooltipText, .size = {.bytes = 133'124}, .checksumKey = 0xE2F1U},
    {.profile = TableProfile::ItemLevelTooltip, .size = {.bytes = 13'060}, .checksumKey = 0xE2F1U},
}};

// A profile whose header has one count, of the records of one size that follow it.
struct CountedProfile {
    TableProfile profile = TableProfile::CwScript;
    // The bytes that start the file, before the count; none in most profiles.
    std::span<const std::byte> signature{};
    // A count of 32 bits, signed (i32) or not (u32).
    bool signedCount = false;
    std::string_view countName{};
    std::uint64_t recordSize = 0;
    // The key of the checksum stored after the records, which covers every byte after the header.
    std::optional<std::uint32_t> checksumKey = std::nullopt;
};

constexpr std::array<std::byte, 4> kCwScriptSignature{std::byte{0x43}, std::byte{0x57}, std::byte{0x53},
                                                      std::byte{0x00}};

constexpr CountedProfile kCwScript{
    .profile = TableProfile::CwScript, .signature = kCwScriptSignature, .countName = "n", .recordSize = 28};
constexpr CountedProfile kBuffEffect{
    .profile = TableProfile::BuffEffect, .countName = "N", .recordSize = 158, .checksumKey = 0xE2F1U};
constexpr CountedProfile kMonsterSkill{
    .profile = TableProfile::MonsterSkill, .signedCount = true, .countName = "N", .recordSize = 48};

// The movereq: a count in clear and 50 places for records of 84 bytes. The file has every place, and the
// count says how many of them, from the first one, are records.
constexpr std::int64_t kMoveReqPlaces = 50;
constexpr std::size_t kMoveReqHeaderSize = sizeof(std::int32_t);
constexpr FixedProfile kMoveReq{
    .profile = TableProfile::MoveReq,
    .size = {.bytes = kMoveReqHeaderSize + (static_cast<std::uint64_t>(kMoveReqPlaces) * 84)}};

// The Mix: a header of 14 counts, encrypted by the continuous BUX, each one at most 1000, and records of 656
// bytes.
constexpr std::size_t kMixCounts = 14;
constexpr std::array<std::string_view, kMixCounts> kMixCountNames{
    "count 1", "count 2", "count 3",  "count 4",  "count 5",  "count 6",  "count 7",
    "count 8", "count 9", "count 10", "count 11", "count 12", "count 13", "count 14"};
constexpr std::int64_t kMixLargestCount = 1'000;
constexpr std::uint64_t kMixRecordSize = 656;

// The pet: a header of 12 bytes in clear (the version, A and N), N records of 16 + 8 × A bytes and the
// checksum, which covers the records.
constexpr std::size_t kPetHeaderSize = 12;
constexpr std::size_t kPetAAt = 4;
constexpr std::size_t kPetNAt = 8;
constexpr std::uint64_t kPetRecordStart = 16;
constexpr std::uint64_t kPetBytesPerPlace = 8;
constexpr std::uint32_t kPetChecksumKey = 0x7F1DU;

// The Text: the mark 47 54 and the count of texts (u32), then each text after its key and its size (u32).
constexpr std::array<std::byte, 2> kTextMark{std::byte{0x47}, std::byte{0x54}};
constexpr std::size_t kTextHeaderSize = 6;
constexpr std::size_t kTextEntryHeaderSize = 8;
constexpr std::size_t kTextSizeAt = 4;

// The QuestWords: texts, each after a header of 6 bytes, whose size, the i16 at its byte 4, goes from 0 to
// 1024.
constexpr std::size_t kQuestWordsHeaderSize = 6;
constexpr std::size_t kQuestWordsSizeAt = 4;
constexpr std::int64_t kQuestWordsLargestText = 1'024;

// The ServerList: groups of 53 bytes, each followed by a description whose size is the i16 at the byte 51 of
// the group.
constexpr std::size_t kServerListGroupSize = 53;
constexpr std::size_t kServerListDescriptionSizeAt = 51;

// The rule of a checksum stored at the end of a file.
struct ChecksumRule {
    std::uint32_t key = 0;
    // The first byte that the checksum covers, up to the 4 last ones.
    std::size_t start = 0;
    // In the Filter, the profile whose key the knowledge center found by trying every key.
    std::optional<TableProfile> keyFoundByTryingIn = std::nullopt;
};

// The size of the file that a header and its count of records of one size give.
struct CountedSize {
    std::uint64_t headerSize = 0;
    std::uint64_t count = 0;
    std::uint64_t recordSize = 0;
};

constexpr std::string_view kChecksumNotChecked = ", so its checksum is not checked";

[[nodiscard]] const FixedProfile& FixedProfileOf(TableProfile profile) noexcept {
    const auto found = std::ranges::find(kFixedProfiles, profile, &FixedProfile::profile);
    NEXUM_ASSERT(found != kFixedProfiles.end());
    return *found;
}

[[nodiscard]] std::string ProfileName(TableProfile profile) {
    return std::string(TableProfileName(profile));
}

// "1 byte" or "N bytes".
[[nodiscard]] std::string BytesText(std::uint64_t count) {
    return std::to_string(count) + (count == 1 ? " byte" : " bytes");
}

// "1 byte remains" or "N bytes remain".
[[nodiscard]] std::string BytesRemainText(std::uint64_t count) {
    return BytesText(count) + (count == 1 ? " remains" : " remain");
}

// "0x" and `digits` hexadecimal digits, in capital letters.
[[nodiscard]] std::string HexText(std::uint32_t value, std::size_t digits) {
    constexpr std::string_view kHexDigits = "0123456789ABCDEF";
    std::string text(digits, '0');
    for (std::size_t index = digits; index > 0; --index) {
        text[index - 1] = kHexDigits[value % 16U];
        value /= 16U;
    }
    return "0x" + text;
}

// Each byte as two hexadecimal digits, in capital letters, with a space between two bytes: "43 57 53 00".
[[nodiscard]] std::string ByteHexText(std::span<const std::byte> bytes) {
    std::string text;
    for (const std::byte byte : bytes) {
        if (!text.empty()) {
            text += ' ';
        }
        text += HexText(std::to_integer<std::uint32_t>(byte), 2).substr(2);
    }
    return text;
}

// The integer at `at` of `bytes`, which hold it, the lowest byte first.
template <typename Value>
[[nodiscard]] Value IntegerAt(std::span<const std::byte> bytes, std::size_t at) {
    nexum::core::ByteReader reader(bytes.subspan(at, sizeof(Value)));
    const auto value = reader.Read<Value>("a number of a table");
    NEXUM_ASSERT(value.has_value());
    return *value;
}

// Compares the checksum stored in the 4 last bytes of a file that has them with the one computed on the bytes
// that the rule covers.
void CheckChecksum(std::span<const std::byte> file, const ChecksumRule& rule, TableCheck& check) {
    NEXUM_ASSERT(file.size() >= rule.start + kStoredChecksumSize);
    const std::size_t storedAt = file.size() - kStoredChecksumSize;
    const auto stored = IntegerAt<std::uint32_t>(file, storedAt);
    const std::uint32_t computed = TableChecksum(file.subspan(rule.start, storedAt - rule.start), rule.key);
    check.storedChecksum = stored;
    check.computedChecksum = computed;
    if (stored == computed) {
        return;
    }
    constexpr std::size_t kKeyDigits = 4;
    constexpr std::size_t kChecksumDigits = 8;
    std::string warning = "the checksum stored in the 4 last bytes is " + HexText(stored, kChecksumDigits) +
                          ", and the one computed with the key " + HexText(rule.key, kKeyDigits) + " is " +
                          HexText(computed, kChecksumDigits);
    if (rule.keyFoundByTryingIn) {
        warning += ": the knowledge center found this key of the " + ProfileName(*rule.keyFoundByTryingIn) +
                   " by trying every key, and it does not come from the code of the game";
    }
    check.warnings.push_back(std::move(warning));
}

// The size of the profile that the file has, or nothing.
[[nodiscard]] std::optional<FixedSize> MatchingSize(const FixedProfile& profile,
                                                    std::uint64_t size) noexcept {
    if (size == profile.size.bytes) {
        return profile.size;
    }
    if (profile.otherSize && size == profile.otherSize->bytes) {
        return profile.otherSize;
    }
    return std::nullopt;
}

[[nodiscard]] std::string SizeText(const FixedSize& size) {
    return std::to_string(size.bytes) + " (records of " + std::to_string(size.recordSize) + " bytes)";
}

[[nodiscard]] std::string FixedSizeWarning(const FixedProfile& profile, std::uint64_t size) {
    std::string warning =
        "the file has " + BytesText(size) + ", and the profile " + ProfileName(profile.profile) + " has ";
    if (profile.otherSize) {
        warning += SizeText(profile.size) + " or " + SizeText(*profile.otherSize);
    } else {
        warning += std::to_string(profile.size.bytes);
    }
    if (profile.checksumKey) {
        warning += kChecksumNotChecked;
    }
    return warning;
}

void CheckFixed(std::span<const std::byte> file, const FixedProfile& fixed, TableCheck& check) {
    const std::optional<FixedSize> size = MatchingSize(fixed, check.size);
    if (!size) {
        check.warnings.push_back(FixedSizeWarning(fixed, check.size));
        return;
    }
    if (fixed.otherSize) {
        check.recordSize = size->recordSize;
    }
    if (fixed.checksumKey) {
        const std::optional<TableProfile> foundByTrying =
            fixed.keyFoundByTrying ? std::optional<TableProfile>(fixed.profile) : std::nullopt;
        CheckChecksum(file, {.key = *fixed.checksumKey, .start = 0, .keyFoundByTryingIn = foundByTrying},
                      check);
    }
}

// The warning of a file shorter than the header of its profile, whose quantities it cannot give.
[[nodiscard]] std::string HeaderWarning(std::uint64_t size, TableProfile profile, std::size_t headerSize,
                                        bool withChecksum) {
    std::string warning = "the file has " + BytesText(size) + ", and the header of the profile " +
                          ProfileName(profile) + " has " + std::to_string(headerSize);
    if (withChecksum) {
        warning += kChecksumNotChecked;
    }
    return warning;
}

// The warning of a file with no byte in a profile without a header, which has `one` at the least.
[[nodiscard]] std::string NoByteWarning(TableProfile profile, std::string_view one) {
    return "the file has 0 bytes, and the profile " + ProfileName(profile) + " has at least " +
           std::string(one);
}

// The warning of a file that does not start with the bytes of its profile: a signature or a mark.
[[nodiscard]] std::string StartWarning(std::span<const std::byte> file, std::span<const std::byte> expected,
                                       TableProfile profile) {
    return "the file starts with " + ByteHexText(file.first(expected.size())) + ", and the profile " +
           ProfileName(profile) + " starts with " + ByteHexText(expected);
}

// The warning of counts of a header that are negative where the profile takes none, so the size, which they
// give, is not checked.
[[nodiscard]] std::string NegativeCountWarning(std::span<const TableQuantity> quantities,
                                               TableProfile profile, bool withChecksum) {
    std::string warning = "the header has ";
    for (std::size_t index = 0; index < quantities.size(); ++index) {
        if (index > 0) {
            warning += index + 1 == quantities.size() ? " and " : ", ";
        }
        warning += std::string(quantities[index].name) + " = " + std::to_string(quantities[index].value);
    }
    warning += ", and the profile " + ProfileName(profile) + " has no negative count, so its size ";
    warning += withChecksum ? "and its checksum are not checked" : "is not checked";
    return warning;
}

// The size of the file that a header, its records and, with a checksum, the 4 bytes of the checksum give;
// nothing when it does not fit in 64 bits. The count is compared with what 64 bits hold before it is
// multiplied.
[[nodiscard]] std::optional<std::uint64_t> ProfileSize(const CountedSize& counted,
                                                       bool withChecksum) noexcept {
    const std::uint64_t fixedBytes = counted.headerSize + (withChecksum ? kStoredChecksumSize : 0);
    NEXUM_ASSERT(counted.recordSize > 0);
    if (counted.count > (std::numeric_limits<std::uint64_t>::max() - fixedBytes) / counted.recordSize) {
        return std::nullopt;
    }
    return fixedBytes + (counted.count * counted.recordSize);
}

// Compares the size of the file with the one that the count of its header gives, then, when they are the
// same, the stored checksum of a profile that has one.
void CheckCountedSize(std::span<const std::byte> file, TableProfile profile, const CountedSize& counted,
                      const std::optional<ChecksumRule>& checksum, TableCheck& check) {
    const std::optional<std::uint64_t> expected = ProfileSize(counted, checksum.has_value());
    if (expected == check.size) {
        if (checksum) {
            CheckChecksum(file, *checksum, check);
        }
        return;
    }
    std::string warning = "the file has " + BytesText(check.size) + ", and the profile " +
                          ProfileName(profile) + ", with the counts of its header, has ";
    warning += expected ? std::to_string(*expected)
                        : "more than " + std::to_string(std::numeric_limits<std::uint64_t>::max());
    if (checksum) {
        warning += kChecksumNotChecked;
    }
    check.warnings.push_back(std::move(warning));
}

// CWScript, BuffEffect and MonsterSkill: a header with one count, and the records.
void CheckCounted(std::span<const std::byte> file, const CountedProfile& counted, TableCheck& check) {
    const std::size_t headerSize = counted.signature.size() + sizeof(std::uint32_t);
    const bool withChecksum = counted.checksumKey.has_value();
    if (file.size() < headerSize) {
        check.warnings.push_back(HeaderWarning(check.size, counted.profile, headerSize, withChecksum));
        return;
    }
    if (!std::ranges::equal(file.first(counted.signature.size()), counted.signature)) {
        check.warnings.push_back(StartWarning(file, counted.signature, counted.profile));
    }
    const std::size_t countAt = counted.signature.size();
    const std::int64_t count = counted.signedCount ? std::int64_t{IntegerAt<std::int32_t>(file, countAt)}
                                                   : std::int64_t{IntegerAt<std::uint32_t>(file, countAt)};
    check.quantities.push_back({.name = counted.countName, .value = count});
    if (count < 0) {
        check.warnings.push_back(NegativeCountWarning(check.quantities, counted.profile, withChecksum));
        return;
    }
    check.records = static_cast<std::uint64_t>(count);
    std::optional<ChecksumRule> checksum;
    if (counted.checksumKey) {
        checksum = ChecksumRule{.key = *counted.checksumKey, .start = headerSize};
    }
    CheckCountedSize(file, counted.profile,
                     {.headerSize = headerSize, .count = *check.records, .recordSize = counted.recordSize},
                     checksum, check);
}

void CheckMoveReq(std::span<const std::byte> file, TableCheck& check) {
    if (file.size() < kMoveReqHeaderSize) {
        check.warnings.push_back(HeaderWarning(check.size, TableProfile::MoveReq, kMoveReqHeaderSize, false));
        return;
    }
    const std::int64_t count = IntegerAt<std::int32_t>(file, 0);
    check.quantities.push_back({.name = "n", .value = count});
    if (count >= 0) {
        check.records = static_cast<std::uint64_t>(count);
    }
    if (count < 0 || count > kMoveReqPlaces) {
        check.warnings.push_back("the header has n = " + std::to_string(count) +
                                 ", and the profile movereq has the counts from 0 to " +
                                 std::to_string(kMoveReqPlaces));
    } else if (count == 0) {
        check.warnings.emplace_back("the header has n = 0, so the movereq has no record");
    }
    // The size does not depend on the count.
    CheckFixed(file, kMoveReq, check);
}

void CheckMix(std::span<const std::byte> file, TableCheck& check) {
    constexpr std::size_t kHeaderSize = kMixCounts * sizeof(std::int32_t);
    if (file.size() < kHeaderSize) {
        check.warnings.push_back(HeaderWarning(check.size, TableProfile::Mix, kHeaderSize, false));
        return;
    }
    // The counts are decrypted in a copy, and the file is kept as it is.
    std::array<std::byte, kHeaderSize> header{};
    std::ranges::copy(file.first(kHeaderSize), header.begin());
    ApplyBuxContinuous(header);
    std::uint64_t records = 0;
    for (std::size_t index = 0; index < kMixCounts; ++index) {
        const std::int64_t count = IntegerAt<std::int32_t>(header, index * sizeof(std::int32_t));
        check.quantities.push_back({.name = kMixCountNames[index], .value = count});
        if (count > kMixLargestCount) {
            check.warnings.push_back("the " + std::string(kMixCountNames[index]) + " of the header is " +
                                     std::to_string(count) + ", and the profile Mix has at most " +
                                     std::to_string(kMixLargestCount));
        }
        // A negative count adds no record.
        if (count > 0) {
            records += static_cast<std::uint64_t>(count);
        }
    }
    check.records = records;
    CheckCountedSize(file, TableProfile::Mix,
                     {.headerSize = kHeaderSize, .count = records, .recordSize = kMixRecordSize},
                     std::nullopt, check);
}

void CheckPet(std::span<const std::byte> file, TableCheck& check) {
    if (file.size() < kPetHeaderSize) {
        check.warnings.push_back(HeaderWarning(check.size, TableProfile::Pet, kPetHeaderSize, true));
        return;
    }
    const std::int64_t places = IntegerAt<std::int32_t>(file, kPetAAt);
    const std::int64_t count = IntegerAt<std::int32_t>(file, kPetNAt);
    check.quantities.push_back({.name = "A", .value = places});
    check.quantities.push_back({.name = "N", .value = count});
    if (count >= 0) {
        check.records = static_cast<std::uint64_t>(count);
    }
    if (places < 0 || count < 0) {
        check.warnings.push_back(NegativeCountWarning(check.quantities, TableProfile::Pet, true));
        return;
    }
    // At most 16 + 8 × (2^31 − 1), which 64 bits hold.
    const std::uint64_t recordSize =
        kPetRecordStart + (kPetBytesPerPlace * static_cast<std::uint64_t>(places));
    CheckCountedSize(
        file, TableProfile::Pet,
        {.headerSize = kPetHeaderSize, .count = static_cast<std::uint64_t>(count), .recordSize = recordSize},
        ChecksumRule{.key = kPetChecksumKey, .start = kPetHeaderSize}, check);
}

void CheckText(std::span<const std::byte> file, TableCheck& check) {
    if (file.size() < kTextHeaderSize) {
        check.warnings.push_back(HeaderWarning(check.size, TableProfile::Text, kTextHeaderSize, false));
        return;
    }
    if (!std::ranges::equal(file.first(kTextMark.size()), kTextMark)) {
        check.warnings.push_back(StartWarning(file, kTextMark, TableProfile::Text));
    }
    const std::uint32_t count = IntegerAt<std::uint32_t>(file, kTextMark.size());
    check.quantities.push_back({.name = "N", .value = count});
    check.records = count;
    const std::string told =
        std::to_string(count) + (count == 1 ? " text" : " texts") + " that its header tells";
    // Each text takes at least the 8 bytes of its key and its size, so the file ends after as many texts as
    // it holds, never after more than its bytes.
    std::size_t at = kTextHeaderSize;
    for (std::uint32_t text = 0; text < count; ++text) {
        const std::size_t remaining = file.size() - at;
        if (remaining < kTextEntryHeaderSize) {
            std::string warning = "the file ends after " + std::to_string(text) + " of the " + told;
            if (remaining > 0) {
                warning +=
                    ", and " + BytesRemainText(remaining) + ", fewer than the 8 of the header of a text";
            }
            check.warnings.push_back(std::move(warning));
            return;
        }
        const std::uint32_t textSize = IntegerAt<std::uint32_t>(file, at + kTextSizeAt);
        if (textSize > remaining - kTextEntryHeaderSize) {
            check.warnings.push_back("the text at byte " + std::to_string(at) + " has the size " +
                                     std::to_string(textSize) + ", and " +
                                     BytesRemainText(remaining - kTextEntryHeaderSize) + " after its header");
            return;
        }
        at += kTextEntryHeaderSize + textSize;
    }
    if (at < file.size()) {
        check.warnings.push_back(BytesRemainText(file.size() - at) + " after the " + told);
    }
}

void CheckQuestWords(std::span<const std::byte> file, TableCheck& check) {
    if (file.empty()) {
        check.warnings.push_back(NoByteWarning(TableProfile::QuestWords, "1 text"));
    }
    std::uint64_t texts = 0;
    std::size_t at = 0;
    while (at < file.size()) {
        const std::size_t remaining = file.size() - at;
        if (remaining < kQuestWordsHeaderSize) {
            check.warnings.push_back("at byte " + std::to_string(at) + ", " + BytesRemainText(remaining) +
                                     ", fewer than the 6 of the header of a text");
            break;
        }
        // Each header is decrypted in a copy, from its first byte.
        std::array<std::byte, kQuestWordsHeaderSize> header{};
        std::ranges::copy(file.subspan(at, kQuestWordsHeaderSize), header.begin());
        ApplyBuxContinuous(header);
        const std::int64_t textSize = IntegerAt<std::int16_t>(header, kQuestWordsSizeAt);
        if (textSize < 0 || textSize > kQuestWordsLargestText) {
            check.warnings.push_back("the text at byte " + std::to_string(at) + " has the size " +
                                     std::to_string(textSize) +
                                     ", and the profile QuestWords has the sizes from 0 to " +
                                     std::to_string(kQuestWordsLargestText));
            break;
        }
        if (static_cast<std::uint64_t>(textSize) > remaining - kQuestWordsHeaderSize) {
            check.warnings.push_back(
                "the text at byte " + std::to_string(at) + " has the size " + std::to_string(textSize) +
                ", and " + BytesRemainText(remaining - kQuestWordsHeaderSize) + " after its header");
            break;
        }
        at += kQuestWordsHeaderSize + static_cast<std::size_t>(textSize);
        ++texts;
    }
    check.records = texts;
}

void CheckServerList(std::span<const std::byte> file, TableCheck& check) {
    if (file.empty()) {
        check.warnings.push_back(NoByteWarning(TableProfile::ServerList, "1 group"));
    }
    std::uint64_t groups = 0;
    std::size_t at = 0;
    while (at < file.size()) {
        const std::size_t remaining = file.size() - at;
        if (remaining < kServerListGroupSize) {
            check.warnings.push_back("at byte " + std::to_string(at) + ", " + BytesRemainText(remaining) +
                                     ", fewer than the 53 of a group");
            break;
        }
        // Each group is decrypted in a copy, from its first byte.
        std::array<std::byte, kServerListGroupSize> group{};
        std::ranges::copy(file.subspan(at, kServerListGroupSize), group.begin());
        ApplyBuxContinuous(group);
        const std::int64_t descriptionSize = IntegerAt<std::int16_t>(group, kServerListDescriptionSizeAt);
        const std::size_t after = remaining - kServerListGroupSize;
        if (descriptionSize < 0 || static_cast<std::uint64_t>(descriptionSize) > after) {
            check.warnings.push_back("the group at byte " + std::to_string(at) +
                                     " gives its description the size " + std::to_string(descriptionSize) +
                                     ", and " + BytesRemainText(after) + " after the group");
            break;
        }
        at += kServerListGroupSize + static_cast<std::size_t>(descriptionSize);
        ++groups;
    }
    check.records = groups;
}

} // namespace

TableCheck CheckTable(std::span<const std::byte> file, TableProfile profile) {
    TableCheck check;
    check.size = file.size();
    switch (profile) {
    case TableProfile::Mix:
        CheckMix(file, check);
        break;
    case TableProfile::Pet:
        CheckPet(file, check);
        break;
    case TableProfile::QuestWords:
        CheckQuestWords(file, check);
        break;
    case TableProfile::MoveReq:
        CheckMoveReq(file, check);
        break;
    case TableProfile::CwScript:
        CheckCounted(file, kCwScript, check);
        break;
    case TableProfile::BuffEffect:
        CheckCounted(file, kBuffEffect, check);
        break;
    case TableProfile::Text:
        CheckText(file, check);
        break;
    case TableProfile::ServerList:
        CheckServerList(file, check);
        break;
    case TableProfile::MonsterSkill:
        CheckCounted(file, kMonsterSkill, check);
        break;
    default:
        CheckFixed(file, FixedProfileOf(profile), check);
        break;
    }
    return check;
}

} // namespace muimport::formats
