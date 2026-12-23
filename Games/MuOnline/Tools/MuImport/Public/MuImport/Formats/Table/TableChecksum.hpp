#pragma once

// The checksum of the data tables of the original game, as the knowledge center describes it
// (docs/specs/formatos/tabelas-de-dados.md, "Criptografia e ofuscação", "Checksum"). A table that has one
// keeps it in its 4 last bytes, and the checksum is computed on the bytes before them that its profile names,
// still encrypted, with the key of the table. The key does not tell the table: several tables share one.

#include <cstddef>
#include <cstdint>
#include <span>

namespace muimport::formats {

// The checksum of `bytes` with the key `key`. It starts at the key times 512 and mixes in each whole word of
// 4 bytes, little-endian, in turn: by XOR when the index of the word plus the key is even, by a sum when it
// is odd; and, at every fourth word from the first, also by XOR with the key plus the checksum, shifted right
// by the index of the word modulo 8, plus 1. Every sum keeps only its 32 lowest bits. The bytes after the
// last whole word do not count, so fewer than 4 bytes give the key times 512: this last result is a rule of
// the knowledge center, not of the game.
[[nodiscard]] std::uint32_t TableChecksum(std::span<const std::byte> bytes, std::uint32_t key) noexcept;

} // namespace muimport::formats
