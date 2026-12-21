#pragma once

// The identification of an audio file of the installation by its content, never by its extension (CA-09 of
// slice 7, the plan of slice 7, "Os áudios no muimport").

#include <cstddef>
#include <span>

#include "MuImport/Formats/Audio/AudioIdentity.hpp"

namespace muimport::formats {

// Identifies the bytes of a whole file: a WAV, when they start with "RIFF" and "WAVE" (IdentifyWav); an Ogg,
// when they start with "OggS" (IdentifyOgg); an MP3, when they start with an ID3v2 tag or have a first frame
// among their first kMp3SearchBytes (IdentifyMp3); and otherwise a kind that is not known, with the warning.
// The search of the frames of an MP3 comes last, since a frame may be found in the bytes of any file.
[[nodiscard]] AudioIdentity IdentifyAudio(std::span<const std::byte> file);

} // namespace muimport::formats
