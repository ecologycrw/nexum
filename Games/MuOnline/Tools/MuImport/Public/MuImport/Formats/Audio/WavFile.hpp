#pragma once

// The identification of a WAV, by the public format of the RIFF/WAVE of Microsoft and IBM, and by the
// WAVEFORMATEXTENSIBLE of Microsoft for the format 0xFFFE (the plan of slice 7, "Os áudios no muimport"): the
// header of the RIFF, "RIFF", its size and "WAVE", and then the chunks, each one a name of 4 bytes, a size
// and its bytes, completed to an even number, until the chunks "fmt " and "data" are found, in any order,
// among the first 1,000 chunks. The size of the RIFF is not compared with the file, and nothing after the two
// chunks is read, the samples of "data" included: a file with bytes after its chunks, or whose "data" is cut,
// gives no warning.

#include <cstddef>
#include <optional>
#include <span>

#include "MuImport/Formats/Audio/AudioIdentity.hpp"

namespace muimport::formats {

// The chunks that the search reads at most, "fmt " and "data" included (INV-12).
inline constexpr std::size_t kMostWavChunks = 1'000;

// Identifies the bytes of a whole file as a WAV, or gives nothing when they are not one: they do not start
// with "RIFF", or the bytes of the file from byte 8 are not "WAVE", or its start. A file that starts with
// "RIFF" and ends before "WAVE" is a WAV whose header is cut.
//
// The chunk "fmt " has at least 16 bytes: the format, the channels, the samples per second, the bytes per
// second, the alignment of a block and the bits per sample, 16-bit and 32-bit numbers, the lowest byte first.
// The format gives the kind: 1 is PCM, and 0xFFFE is PCM when its subformat, the 16 bytes from byte 24 of the
// chunk, is the one of PCM; 2 (Microsoft) and 0x11 (IMA) are ADPCM; any other format is another WAV, with a
// warning. Every chunk is compared with the bytes that remain before it is read or skipped. A header that is
// cut gives a warning and ends the reading, with what was read until then: a file that ends before "fmt " has
// no numbers, and its kind is another WAV. A search that reaches kMostWavChunks without the two chunks ends
// the same way, with its own warning. The first "fmt " and the first "data" count, and another chunk of the
// same name is skipped like any other.
[[nodiscard]] std::optional<AudioIdentity> IdentifyWav(std::span<const std::byte> file);

} // namespace muimport::formats
