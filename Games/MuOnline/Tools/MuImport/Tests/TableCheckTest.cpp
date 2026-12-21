// The check of the data tables of fixed size against their profiles (CA-07 of slice 7), with the sizes and
// the keys of the table of the profiles of the plan of slice 7, which comes from docs/specs/formatos/
// tabelas-de-dados.md of the knowledge center ("Visão geral", "Estrutura" and "Formatos antigos") and its
// finding knowledge/formatos/2026-12-01-tabelas-de-dados.md (2.1, 2.3 and A.4): a file of each profile,
// written here, the same as its profile, and each difference as a warning with its exact reason.
//
// The bytes of each file count 0, 1, 2... going around after 255. The checksum that the test stores at the
// end of a file, and each other checksum here, was computed before the tests by an implementation of the
// checksum of its own, in Python, from the description alone, on the bytes as the file keeps them; the test
// writes it byte by byte, the lowest first.
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "MuImport/Formats/Table/TableCheck.hpp"
#include "MuImport/Formats/Table/TableProfile.hpp"

namespace {

using Bytes = std::vector<std::byte>;
using muimport::formats::CheckTable;
using muimport::formats::TableCheck;
using muimport::formats::TableProfile;
using muimport::formats::TableProfileName;

// 0, 1, 2... as many bytes as asked, going around after 255.
[[nodiscard]] Bytes Counting(std::size_t count) {
    Bytes bytes;
    bytes.reserve(count);
    for (std::size_t index = 0; index < count; ++index) {
        bytes.push_back(static_cast<std::byte>(index % 256));
    }
    return bytes;
}

// The 4 bytes of a stored checksum, the lowest first.
void AppendChecksum(Bytes& bytes, std::uint32_t checksum) {
    bytes.push_back(static_cast<std::byte>(checksum & 0xFFU));
    bytes.push_back(static_cast<std::byte>((checksum >> 8U) & 0xFFU));
    bytes.push_back(static_cast<std::byte>((checksum >> 16U) & 0xFFU));
    bytes.push_back(static_cast<std::byte>(checksum >> 24U));
}

// A file of `size` bytes: the counting bytes, and, when `checksum` is given, the counting bytes but the 4
// last ones, which keep it.
[[nodiscard]] Bytes TableFile(std::size_t size, std::optional<std::uint32_t> checksum) {
    if (!checksum) {
        return Counting(size);
    }
    Bytes bytes = Counting(size - 4);
    AppendChecksum(bytes, *checksum);
    return bytes;
}

struct ProfileFile {
    TableProfile profile;
    std::size_t size;
    // The checksum of the counting bytes before the 4 last ones, with the key of the profile, in a profile
    // with a checksum.
    std::optional<std::uint32_t> checksum;
    // In a profile with two sizes, the size of the records of this size.
    std::optional<std::uint32_t> recordSize;
};

// Each size of each profile of fixed size, from the table of the plan.
constexpr std::array<ProfileFile, 24> kProfileFiles{{
    {TableProfile::Gate, 7'168, std::nullopt, std::nullopt},
    // Key 0x3E7D.
    {TableProfile::Filter, 20'004, 0xD29AE4D6U, std::nullopt},
    // Key 0x2BC1.
    {TableProfile::FilterName, 10'004, 0xFBD1B12AU, std::nullopt},
    {TableProfile::ItemAddOption, 131'072, std::nullopt, std::nullopt},
    // Key 0xE5F1.
    {TableProfile::ItemSetType, 32'772, 0x775C147FU, std::nullopt},
    // Key 0xA2F1.
    {TableProfile::ItemSetOption, 7'044, 0x659DDA96U, std::nullopt},
    {TableProfile::NpcDialogue, 5'104, std::nullopt, std::nullopt},
    {TableProfile::QuestProgress, 37'515, std::nullopt, std::nullopt},
    {TableProfile::Quest, 148'800, std::nullopt, std::nullopt},
    // Key 0x5A18, with records of 88 and of 108 bytes.
    {TableProfile::Skill, 57'204, 0x1A5DC5C6U, 88U},
    {TableProfile::Skill, 70'204, 0x94D11D60U, 108U},
    {TableProfile::SocketItem, 15'600, std::nullopt, std::nullopt},
    {TableProfile::JewelOfHarmonyOption, 5'400, std::nullopt, std::nullopt},
    {TableProfile::Slide, 41'008, std::nullopt, std::nullopt},
    // Key 0x2BC1.
    {TableProfile::MasterSkillTreeData, 12'292, 0x0BBCD224U, std::nullopt},
    // Key 0x2BC1.
    {TableProfile::MasterSkillTooltip, 315'396, 0x8AAC605FU, std::nullopt},
    // Key 0x2BC1, on 11,645 bytes, whose last one is after the last whole word.
    {TableProfile::Minimap, 11'649, 0xB69466EFU, std::nullopt},
    {TableProfile::Credit, 13'200, std::nullopt, std::nullopt},
    // Key 0xE2F1, with records of 84 and of 104 bytes.
    {TableProfile::Item, 688'132, 0xE94875D5U, 84U},
    {TableProfile::Item, 851'972, 0x124FEF26U, 104U},
    {TableProfile::Dialog, 204'800, std::nullopt, std::nullopt},
    // Key 0xE2F1.
    {TableProfile::ItemTooltip, 1'015'812, 0x8F356621U, std::nullopt},
    {TableProfile::ItemTooltipText, 133'124, 0x310EB2ACU, std::nullopt},
    {TableProfile::ItemLevelTooltip, 13'060, 0xAFDE1AA7U, std::nullopt},
}};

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

TEST_CASE(
    "[0007-CA-07] a file of each profile of fixed size, written by the test, is the same as its profile") {
    for (const ProfileFile& expected : kProfileFiles) {
        CAPTURE(TableProfileName(expected.profile));
        CAPTURE(expected.size);
        const TableCheck check = CheckTable(TableFile(expected.size, expected.checksum), expected.profile);
        CHECK(Lines(check.warnings) == "");
        CHECK(check.size == expected.size);
        CHECK(check.recordSize == expected.recordSize);
        CHECK(check.storedChecksum == expected.checksum);
        CHECK(check.computedChecksum == expected.checksum);
    }
}

TEST_CASE("[0007-CA-07] a file of another size than its profile gives a warning with both sizes") {
    for (const std::size_t size : {std::size_t{7'167}, std::size_t{7'169}}) {
        const TableCheck check = CheckTable(Counting(size), TableProfile::Gate);
        CHECK(Lines(check.warnings) ==
              "the file has " + std::to_string(size) + " bytes, and the profile Gate has 7168\n");
        CHECK(check.size == size);
    }
    CHECK(WarningsOf({}, TableProfile::Credit) == "the file has 0 bytes, and the profile credit has 13200\n");
    CHECK(WarningsOf(Counting(1), TableProfile::Dialog) ==
          "the file has 1 byte, and the profile Dialog has 204800\n");
}

TEST_CASE("[0007-CA-07] after a size that is not the one of its profile, the checksum is not checked") {
    const TableCheck shorter = CheckTable(Counting(20'003), TableProfile::Filter);
    CHECK(Lines(shorter.warnings) == "the file has 20003 bytes, and the profile Filter has 20004, so its "
                                     "checksum is not checked\n");
    CHECK_FALSE(shorter.storedChecksum.has_value());
    CHECK_FALSE(shorter.computedChecksum.has_value());

    // The file of the profile with one more byte.
    Bytes longer = TableFile(13'060, 0xAFDE1AA7U);
    longer.push_back(std::byte{0});
    const TableCheck check = CheckTable(longer, TableProfile::ItemLevelTooltip);
    CHECK(Lines(check.warnings) ==
          "the file has 13061 bytes, and the profile ItemLevelTooltip has 13060, so its "
          "checksum is not checked\n");
    CHECK_FALSE(check.storedChecksum.has_value());
    CHECK_FALSE(check.computedChecksum.has_value());

    CHECK(WarningsOf({}, TableProfile::Minimap) ==
          "the file has 0 bytes, and the profile Minimap has 11649, so its checksum is not checked\n");
}

TEST_CASE("[0007-CA-07] a Skill or an Item of another size gives both sizes of its records") {
    const TableCheck skill = CheckTable(Counting(57'205), TableProfile::Skill);
    CHECK(Lines(skill.warnings) ==
          "the file has 57205 bytes, and the profile Skill has 57204 (records of 88 "
          "bytes) or 70204 (records of 108 bytes), so its checksum is not checked\n");
    CHECK_FALSE(skill.recordSize.has_value());
    CHECK_FALSE(skill.storedChecksum.has_value());

    CHECK(WarningsOf(Counting(688'128), TableProfile::Item) ==
          "the file has 688128 bytes, and the profile Item has 688132 (records of 84 bytes) or 851972 "
          "(records of 104 bytes), so its checksum is not checked\n");
}

TEST_CASE("[0007-CA-07] a stored checksum that is not the computed one gives a warning with both") {
    // The checksum of the file, plus 1.
    Bytes file = Counting(10'000);
    AppendChecksum(file, 0xFBD1B12BU);
    const TableCheck check = CheckTable(file, TableProfile::FilterName);
    CHECK(Lines(check.warnings) ==
          "the checksum stored in the 4 last bytes is 0xFBD1B12B, and the one computed "
          "with the key 0x2BC1 is 0xFBD1B12A\n");
    CHECK(check.storedChecksum == 0xFBD1B12BU);
    CHECK(check.computedChecksum == 0xFBD1B12AU);
    CHECK(check.size == 10'004);
}

TEST_CASE("[0007-CA-07] a byte changed before the stored checksum gives a warning") {
    Bytes file = TableFile(7'044, 0x659DDA96U);
    file[100] = std::byte{0xFF};
    const TableCheck check = CheckTable(file, TableProfile::ItemSetOption);
    CHECK(Lines(check.warnings) ==
          "the checksum stored in the 4 last bytes is 0x659DDA96, and the one computed "
          "with the key 0xA2F1 is 0xD2BD4E46\n");
    CHECK(check.computedChecksum == 0xD2BD4E46U);
}

TEST_CASE("[0007-CA-07] the stored checksum is read with its lowest byte first") {
    // The checksum of the Skill of records of 88 bytes, the highest byte first.
    Bytes file = Counting(57'200);
    AppendChecksum(file, 0xC6C55D1AU);
    CHECK(WarningsOf(file, TableProfile::Skill) ==
          "the checksum stored in the 4 last bytes is 0xC6C55D1A, and the one computed with the key "
          "0x5A18 is 0x1A5DC5C6\n");
}

TEST_CASE("[0007-CA-07] a checksum of the Filter that differs says where its key comes from") {
    Bytes file = Counting(20'000);
    AppendChecksum(file, 0);
    CHECK(WarningsOf(file, TableProfile::Filter) ==
          "the checksum stored in the 4 last bytes is 0x00000000, and the one computed with the key "
          "0x3E7D is 0xD29AE4D6: the knowledge center found this key of the Filter by trying every "
          "key, and it does not come from the code of the game\n");
}

} // namespace
