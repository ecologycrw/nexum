// The identification of an audio file of the installation by its content (the plan of slice 7, "Os áudios no
// muimport").

#include "MuImport/Formats/Audio/AudioFile.hpp"

#include <cstddef>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <utility>

#include "MuImport/Formats/Audio/AudioIdentity.hpp"
#include "MuImport/Formats/Audio/Mp3File.hpp"
#include "MuImport/Formats/Audio/OggFile.hpp"
#include "MuImport/Formats/Audio/WavFile.hpp"

namespace muimport::formats {

AudioIdentity IdentifyAudio(std::span<const std::byte> file) {
    for (const auto identify : {IdentifyWav, IdentifyOgg, IdentifyMp3}) {
        if (std::optional<AudioIdentity> identity = identify(file)) {
            return std::move(*identity);
        }
    }
    AudioIdentity identity;
    identity.kind = AudioKind::Unknown;
    identity.warnings.push_back(
        "the kind is not known: the file starts neither with \"RIFF\" and \"WAVE\" (a WAV) nor with \"OggS\" "
        "(an Ogg), and no frame of MPEG audio with a second header where it ends starts in its first " +
        std::to_string(kMp3SearchBytes) + " bytes (an MP3)");
    return identity;
}

} // namespace muimport::formats
