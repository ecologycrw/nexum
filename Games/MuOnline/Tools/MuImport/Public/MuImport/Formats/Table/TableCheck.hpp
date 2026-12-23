#pragma once

// The check of a data table of the original game against its profile, as the knowledge center describes it
// (docs/specs/formatos/tabelas-de-dados.md, "Visão geral", "Estrutura", "Formatos antigos" and "Leitura passo
// a passo", in the table of the profiles of the plan of slice 7): first the size, with the quantities that it
// depends on, each one compared with the bytes that remain before anything is counted on it, then the
// checksum, computed on the bytes still encrypted. Only the quantities and the sizes that a profile encrypts
// are decrypted, in a copy of their own, and the texts are not read. No memory is asked for a quantity of the
// file.
//
// A difference from the profile is a warning with its reason, never a refusal (decision 3 of slice 7). The
// check is stricter than the original game, as the knowledge center advises: a file cut or with another size
// is not the same as its profile, even where the game would read it.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "MuImport/Formats/Table/TableProfile.hpp"

namespace muimport::formats {

// A number of the header of a table, with its name: "A" and "N" in the pet, "count 1" to "count 14" in the
// Mix. The name is a constant text of the check.
struct TableQuantity {
    std::string_view name;
    std::int64_t value = 0;

    friend bool operator==(const TableQuantity&, const TableQuantity&) = default;
};

struct TableCheck {
    // The size of the file.
    std::uint64_t size = 0;
    // In a profile with a header of quantities, its numbers as the file keeps them, decrypted in the Mix, in
    // their order: the 14 counts of the Mix, A and N of the pet, and the count of the records or of the texts
    // of the movereq, the CWScript, the BuffEffect, the Text and the MonsterSkill. Empty in another profile
    // and when the file is shorter than the header.
    std::vector<TableQuantity> quantities;
    // In a profile with quantities, the records or the texts of the file: the ones that its header tells,
    // when the count is not negative (in the Mix, the sum of its counts that are not negative); in the
    // QuestWords and in the ServerList, which have no header, the whole texts or groups before the end of the
    // file or before the first difference. Nothing in a profile without quantities.
    std::optional<std::uint64_t> records;
    // In a profile whose records have two sizes (Skill and Item), the size of the records that the size of
    // the file tells; nothing in another profile, and when the file has none of the sizes of the profile.
    std::optional<std::uint32_t> recordSize;
    // In a profile with a checksum, when the file has a size of the profile: the checksum stored in its 4
    // last bytes, little-endian, and the one computed with the key of the profile on the bytes before them.
    std::optional<std::uint32_t> storedChecksum;
    std::optional<std::uint32_t> computedChecksum;
    // Each difference from the profile, with its reason, in the order in which the check finds them: the
    // header and its quantities, then the size or the texts, and last the checksum, which is not checked
    // after a difference in the size; the warning of that difference says so. Empty when the file is the same
    // as its profile.
    std::vector<std::string> warnings;

    friend bool operator==(const TableCheck&, const TableCheck&) = default;
};

// Checks the bytes of a whole table file against the profile that its path gave (TableIdentityOf). Most
// profiles have a fixed size, or two: Skill and Item, one for each size of their records. The others:
// - Mix: a header of 14 counts (i32), encrypted by the continuous BUX, and records of 656 bytes, as many as
//   the sum of the counts that are not negative; a count above 1000 is a difference;
// - pet: a header of 12 bytes in clear (a version, then A and N, i32), N records of 16 + 8 × A bytes and the
//   checksum, which covers the records; a negative A or N is a difference;
// - movereq: a count (i32) in clear and 50 places for records of 84 bytes, so always 4,204 bytes; the count
//   says how many places, from the first one, are records, and one out of 1 to 50 is a difference;
// - MonsterSkill: a count (i32) in clear and records of 48 bytes; a negative count is a difference;
// - CWScript: the signature 43 57 53 00, a count (u32) and records of 28 bytes, all in clear;
// - BuffEffect: a count (u32) in clear, records of 158 bytes and the checksum, which covers the records;
// - Text: the mark 47 54, a count of texts (u32) and each text after its key and its size (u32), in clear,
//   with no byte after the last one;
// - QuestWords: texts until the end of the file, each after a header of 6 bytes encrypted by the BUX from its
//   first byte, whose size (i16 at its byte 4) goes from 0 to 1024; a header cut at the end is a difference,
//   and so is a file with no byte;
// - ServerList: groups of 53 bytes until the end of the file, each encrypted by the BUX from its first byte
//   and followed by a description, whose size is the i16 at the byte 51 of the group; a file with no byte is
//   a difference.
// The checksum of a profile that has one covers every byte before the 4 last ones, after the header in the
// pet and in the BuffEffect. In the Filter, a checksum that differs says that its key does not come from the
// code of the game.
[[nodiscard]] TableCheck CheckTable(std::span<const std::byte> file, TableProfile profile);

} // namespace muimport::formats
