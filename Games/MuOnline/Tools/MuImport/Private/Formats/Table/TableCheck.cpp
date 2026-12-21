// The check of the data tables of the original game against their profiles, with the sizes and the keys of
// the checksums of the knowledge center (docs/specs/formatos/tabelas-de-dados.md, "Visão geral", "Estrutura"
// and "Formatos antigos", and the finding knowledge/formatos/2026-12-01-tabelas-de-dados.md, 2.1, 2.3 and
// A.4, in the table of the profiles of the plan of slice 7).

#include "MuImport/Formats/Table/TableCheck.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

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

[[nodiscard]] const FixedProfile& FixedProfileOf(TableProfile profile) noexcept {
    const auto found = std::ranges::find(kFixedProfiles, profile, &FixedProfile::profile);
    NEXUM_ASSERT(found != kFixedProfiles.end());
    return *found;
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

[[nodiscard]] std::string SizeText(const FixedSize& size) {
    return std::to_string(size.bytes) + " (records of " + std::to_string(size.recordSize) + " bytes)";
}

[[nodiscard]] std::string SizeWarning(const FixedProfile& profile, std::uint64_t size) {
    std::string warning = "the file has " + std::to_string(size) + (size == 1 ? " byte" : " bytes") +
                          ", and the profile " + std::string(TableProfileName(profile.profile)) + " has ";
    if (profile.otherSize) {
        warning += SizeText(profile.size) + " or " + SizeText(*profile.otherSize);
    } else {
        warning += std::to_string(profile.size.bytes);
    }
    if (profile.checksumKey) {
        warning += ", so its checksum is not checked";
    }
    return warning;
}

// The checksum stored in the 4 last bytes of the file, which has at least them.
[[nodiscard]] std::uint32_t StoredChecksum(std::span<const std::byte> file) {
    nexum::core::ByteReader reader(file.last(kStoredChecksumSize));
    auto stored = reader.Read<std::uint32_t>("the stored checksum");
    NEXUM_ASSERT(stored.has_value());
    return *stored;
}

// Compares the stored checksum of a file of a size of its profile with the computed one.
void CheckChecksum(std::span<const std::byte> file, const FixedProfile& profile, std::uint32_t key,
                   TableCheck& check) {
    const std::uint32_t stored = StoredChecksum(file);
    const std::uint32_t computed = TableChecksum(file.first(file.size() - kStoredChecksumSize), key);
    check.storedChecksum = stored;
    check.computedChecksum = computed;
    if (stored == computed) {
        return;
    }
    constexpr std::size_t kKeyDigits = 4;
    constexpr std::size_t kChecksumDigits = 8;
    std::string warning = "the checksum stored in the 4 last bytes is " + HexText(stored, kChecksumDigits) +
                          ", and the one computed with the key " + HexText(key, kKeyDigits) + " is " +
                          HexText(computed, kChecksumDigits);
    if (profile.keyFoundByTrying) {
        warning += ": the knowledge center found this key of the " +
                   std::string(TableProfileName(profile.profile)) +
                   " by trying every key, and it does not come from the code of the game";
    }
    check.warnings.push_back(std::move(warning));
}

} // namespace

TableCheck CheckTable(std::span<const std::byte> file, TableProfile profile) {
    const FixedProfile& fixed = FixedProfileOf(profile);
    TableCheck check;
    check.size = file.size();
    const std::optional<FixedSize> size = MatchingSize(fixed, check.size);
    if (!size) {
        check.warnings.push_back(SizeWarning(fixed, check.size));
        return check;
    }
    if (fixed.otherSize) {
        check.recordSize = size->recordSize;
    }
    if (fixed.checksumKey) {
        CheckChecksum(file, fixed, *fixed.checksumKey, check);
    }
    return check;
}

} // namespace muimport::formats
