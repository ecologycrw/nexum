#pragma once

// The identification of an Ogg Vorbis, by the public formats of the Ogg of RFC 3533 and of the Vorbis I of
// the Xiph.org (the plan of slice 7, "Os áudios no muimport"): the first page of the file, and the first
// packet of that page, which is the identification of a Vorbis. Nothing after the fields of that
// identification that the plan names is read: the checksum and the other fields of the page, the rest of the
// identification and the pages after the first one.

#include <cstddef>
#include <optional>
#include <span>

#include "MuImport/Formats/Audio/AudioIdentity.hpp"

namespace muimport::formats {

// Identifies the bytes of a whole file as an Ogg, or gives nothing when they do not start with "OggS".
//
// The header of the first page has 27 bytes before its table of segments: "OggS", its version at byte 4,
// which is 0, and its flags at byte 5, which have 0x02, the start of a stream; the count of its segments is
// at byte 26, and its table, one byte per segment, follows. The first packet starts after the table and takes
// the segments up to the first one of fewer than 255 bytes, or all of them when it goes on in the next page.
// Its first 16 bytes are the identification of a Vorbis: the type 1, "vorbis", the version, which is 0, in 32
// bits, the channels, more than 0, in 8 bits, and the samples per second, more than 0, in 32 bits, the lowest
// byte first. A file whose first page or first packet is another one is another Ogg, with a warning, and so
// is a file whose header is cut: the reading ends at the first warning, and another Ogg has no numbers.
[[nodiscard]] std::optional<AudioIdentity> IdentifyOgg(std::span<const std::byte> file);

} // namespace muimport::formats
