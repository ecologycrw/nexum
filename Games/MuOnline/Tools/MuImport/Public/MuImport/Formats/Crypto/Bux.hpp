#pragma once

// The BUX of the original game, which the data tables and the attributes of the maps use, as the knowledge
// center describes it (docs/specs/formatos/tabelas-de-dados.md, "Criptografia e ofuscação", "BUX", and
// docs/specs/formatos/atributos-de-terreno-att.md, section 4.2, where it is the Xor3): each byte is mixed by
// XOR with a key of 3 bytes, FC CF AB, taken in turn. The same step encrypts and decrypts, and the size never
// changes.
//
// The attributes take the key continuous, from the first byte of the file, after the map cipher.
// A table takes the key in one of two ways: continuous, counting the bytes of a whole block, or per record,
// starting the key again at the first byte of each record. The two give the same bytes only when the size of
// a record is a multiple of 3.

#include <cstddef>
#include <span>

namespace muimport::formats {

// Applies the BUX in place, with the key counted from the first byte of `bytes` to the last.
void ApplyBuxContinuous(std::span<std::byte> bytes) noexcept;

// Applies the BUX in place, with the key started again at each record of `recordSize` bytes. A last record
// shorter than the others also starts the key again. `recordSize` is never 0.
void ApplyBuxPerRecord(std::span<std::byte> bytes, std::size_t recordSize) noexcept;

} // namespace muimport::formats
