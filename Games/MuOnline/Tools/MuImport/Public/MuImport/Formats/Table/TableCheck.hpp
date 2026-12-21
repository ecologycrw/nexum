#pragma once

// The check of a data table of the original game against its profile, as the knowledge center describes it
// (docs/specs/formatos/tabelas-de-dados.md, "Visão geral", "Estrutura", "Formatos antigos" and "Leitura passo
// a passo", in the table of the profiles of the plan of slice 7): first the size, then the checksum, computed
// on the bytes still encrypted. Nothing is decrypted, and the texts are not read.
//
// A difference from the profile is a warning with its reason, never a refusal (decision 3 of slice 7). The
// check is stricter than the original game, as the knowledge center advises: a file cut or with another size
// is not the same as its profile, even where the game would read it.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "MuImport/Formats/Table/TableProfile.hpp"

namespace muimport::formats {

struct TableCheck {
    // The size of the file.
    std::uint64_t size = 0;
    // In a profile whose records have two sizes (Skill and Item), the size of the records that the size of
    // the file tells; nothing in another profile, and when the file has none of the sizes of the profile.
    std::optional<std::uint32_t> recordSize;
    // In a profile with a checksum, when the file has a size of the profile: the checksum stored in its 4
    // last bytes, little-endian, and the one computed with the key of the profile on the bytes before them.
    std::optional<std::uint32_t> storedChecksum;
    std::optional<std::uint32_t> computedChecksum;
    // Each difference from the profile, with its reason, in this order: a size that is not the one of the
    // profile, after which the checksum is not checked; and a stored checksum that is not the computed one.
    // Empty when the file is the same as its profile.
    std::vector<std::string> warnings;
};

// Checks the bytes of a whole table file against the profile that its path gave (TableIdentityOf). Every
// profile today has a fixed size, or two: Skill and Item, one for each size of their records. The checksum of
// a profile that has one covers every byte before the 4 last ones. In the Filter, a checksum that differs
// says that its key does not come from the code of the game.
[[nodiscard]] TableCheck CheckTable(std::span<const std::byte> file, TableProfile profile);

} // namespace muimport::formats
