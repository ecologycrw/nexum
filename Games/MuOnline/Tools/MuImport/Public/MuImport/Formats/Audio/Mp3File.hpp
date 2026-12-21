#pragma once

// The identification of an MP3, by the public formats of the MPEG-1 and MPEG-2 audio (ISO/IEC 11172-3 and
// 13818-3) and of the ID3v2 tag (the plan of slice 7, "Os áudios no muimport"): the tag at the start of the
// file is skipped, and the first frame is searched among the first 64 KiB after it, a header whose fields are
// valid and whose frame ends where a second valid header starts. Nothing after the second header is read.

#include <cstddef>
#include <optional>
#include <span>

#include "MuImport/Formats/Audio/AudioIdentity.hpp"

namespace muimport::formats {

// The bytes after the ID3v2 tag, or from the start of a file without one, where the first frame may start
// (INV-12).
inline constexpr std::size_t kMp3SearchBytes = 65'536;

// Identifies the bytes of a whole file as an MP3, or gives nothing when they do not start with an ID3v2 tag
// and no first frame starts among their first kMp3SearchBytes. A file that starts with a tag always has an
// identification: an MP3, or a kind that is not known, with the warning of its header that is cut or of the
// frame that is not found.
//
// The tag has the pattern of the norm: "ID3", the two numbers of its version, each one below 0xFF, its flags,
// and its size in 4 bytes of 7 bits, each one below 0x80, the highest first. It takes those 10 bytes, its
// size and, when its flag 0x10 is set, a footer of 10 bytes. Bytes that break the pattern, in as many of
// those 10 bytes as the file has, are not a tag, and the search starts at byte 0.
//
// A header of a frame has the 11 bits of the sync; the version MPEG-1 or MPEG-2; the layer I, II or III; a
// bitrate of the table of its version and layer, and not the free one, whose frame has no size in the header;
// and a sample rate of its version. Its frame takes (12 × bitrate ÷ rate + padding) × 4 bytes in layer I,
// 72 × bitrate ÷ rate + padding in layer III of MPEG-2, and 144 × bitrate ÷ rate + padding in the others, the
// bitrate in bits per second, each division rounded down. The second header is checked by the same rules, and
// its fields may be others. A header that has no valid second header where its frame ends, also because the
// file ends before the 4 bytes of that header, is not the first frame, and the search goes on. The channels
// are 1 in the mode mono and 2 in the others.
[[nodiscard]] std::optional<AudioIdentity> IdentifyMp3(std::span<const std::byte> file);

} // namespace muimport::formats
