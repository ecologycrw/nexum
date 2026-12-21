#pragma once

// What the identification of an audio file of the installation gives (CA-09 of slice 7): its kind, known by
// its content and never by its extension, the numbers of its header and what the reading noticed. Only the
// header is read: nothing of the audio is decoded, converted or copied, and no library reads it. The rules
// come from the public formats, and not from the original game, which only plays the files (the plan of slice
// 7, "Os áudios no muimport").

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace muimport::formats {

// The kinds of audio that the identification tells apart.
enum class AudioKind : std::uint8_t {
    // A WAV whose format is PCM: 1, or 0xFFFE with the subformat PCM.
    WavPcm,
    // A WAV whose format is ADPCM: 2 (Microsoft) or 0x11 (IMA).
    WavAdpcm,
    // A WAV of another format, or one whose header is cut before its format: always with a warning.
    OtherWav,
};

// The numbers of the chunk "fmt " of a WAV, as the file writes them.
struct WavFormat {
    // The format: 1 for PCM, 0xFFFE for the extensible one, whose subformat tells the coding.
    std::uint16_t format = 0;
    std::uint16_t channels = 0;
    // The samples per second of each channel.
    std::uint32_t sampleRate = 0;
    std::uint16_t bitsPerSample = 0;

    friend bool operator==(const WavFormat&, const WavFormat&) = default;
};

struct AudioIdentity {
    AudioKind kind = AudioKind::OtherWav;
    // The numbers of a WAV, or nothing when its header is cut before them.
    std::optional<WavFormat> wav;
    // What the reading noticed, each one with its reason, in the order of the file: a kind that the
    // identification does not know, and a header that is cut.
    std::vector<std::string> warnings;
};

} // namespace muimport::formats
