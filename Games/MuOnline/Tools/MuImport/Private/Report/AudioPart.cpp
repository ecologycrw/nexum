#include "AudioPart.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <iterator>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "MuImport/App/AudioFolders.hpp"
#include "MuImport/App/CacheNames.hpp"
#include "MuImport/Convert/FileConversion.hpp"
#include "MuImport/Formats/Audio/AudioIdentity.hpp"
#include "MuImport/Text/MessageText.hpp"
#include "Nexum/Core/Sha256.hpp"
#include "ReportText.hpp"

namespace muimport::report {

namespace {

using app::InstallationCheck;
using formats::AudioKind;
using nexum::assets::CacheEntry;
using nexum::assets::CacheOutcome;

// Whether an entry is an audio file, which its extension tells.
[[nodiscard]] bool IsAudioFile(const CacheEntry& entry) {
    const std::optional<convert::SourceKind> kind = app::SourceKindOf(entry.source);
    return kind && convert::AudioExtensionOf(*kind);
}

// The counts that the index keeps of an identified audio file.
constexpr std::array<std::string_view, 7> kAudioCountNames{
    convert::kCountAudioKind,       convert::kCountAudioBitsPerSample, convert::kCountAudioChannels,
    convert::kCountAudioWavFormat,  convert::kCountAudioMpegLayer,     convert::kCountAudioSampleRate,
    convert::kCountAudioMpegVersion};

// The kinds of audio, in the order of the report, each with its name.
struct AudioKindName {
    AudioKind kind;
    std::string_view name;
};

constexpr std::array<AudioKindName, 7> kAudioKindNames{{
    {.kind = AudioKind::WavPcm, .name = "WAV of PCM"},
    {.kind = AudioKind::WavAdpcm, .name = "WAV of ADPCM"},
    {.kind = AudioKind::OtherWav, .name = "another WAV"},
    {.kind = AudioKind::Mp3, .name = "MP3"},
    {.kind = AudioKind::OggVorbis, .name = "Ogg Vorbis"},
    {.kind = AudioKind::OtherOgg, .name = "another Ogg"},
    {.kind = AudioKind::Unknown, .name = "not known"},
}};

// The value of a count of an entry, and nothing when the index keeps none with that name.
[[nodiscard]] std::optional<std::uint64_t> CountOf(const CacheEntry& entry, std::string_view name) {
    const auto found = std::ranges::find_if(
        entry.counts, [name](const nexum::assets::CacheCount& count) { return count.name == name; });
    return found == entry.counts.end() ? std::nullopt : std::optional(found->value);
}

// The kind of an identified audio file, and nothing when the index does not keep one that this Nexum knows.
[[nodiscard]] std::optional<AudioKind> AudioKindOfEntry(const CacheEntry& entry) {
    const std::optional<std::uint64_t> code = CountOf(entry, convert::kCountAudioKind);
    return code ? convert::AudioKindOfCode(*code) : std::nullopt;
}

// How many files have each value of a number of their headers, and how many have none.
template <typename Value>
struct FilesByValue {
    std::map<Value, std::uint64_t> known;
    std::uint64_t notKnown = 0;

    void Add(const std::optional<Value>& value) {
        if (value) {
            ++known[*value];
        } else {
            ++notKnown;
        }
    }

    // A line for each value, in order, with the name that `nameOf` gives it; and one for the files without a
    // value, when there are any.
    template <typename NameOf>
    [[nodiscard]] std::vector<std::string> Lines(NameOf nameOf) const {
        std::vector<std::string> lines;
        lines.reserve(known.size() + 1);
        for (const auto& [value, files] : known) {
            lines.push_back(nameOf(value) + ": " + Files(files));
        }
        if (notKnown > 0) {
            lines.push_back("not known: " + Files(notKnown));
        }
        return lines;
    }
};

// The version and the layer of the MPEG audio of an MP3.
using MpegVersionAndLayer = std::pair<std::uint64_t, std::uint64_t>;

[[nodiscard]] std::optional<MpegVersionAndLayer> MpegVersionAndLayerOf(const CacheEntry& entry) {
    const std::optional<std::uint64_t> version = CountOf(entry, convert::kCountAudioMpegVersion);
    const std::optional<std::uint64_t> layer = CountOf(entry, convert::kCountAudioMpegLayer);
    return version && layer ? std::optional(MpegVersionAndLayer(*version, *layer)) : std::nullopt;
}

// The audio files of one kind: how many, and how many with each number that only its format has: the bits per
// sample of a WAV, and the version and the layer of an MP3.
struct AudioFilesOfKind {
    std::uint64_t files = 0;
    FilesByValue<std::uint64_t> byBitsPerSample;
    FilesByValue<MpegVersionAndLayer> byMpeg;

    void Add(AudioKind kind, const CacheEntry& entry) {
        ++files;
        if (kind == AudioKind::WavPcm || kind == AudioKind::WavAdpcm || kind == AudioKind::OtherWav) {
            byBitsPerSample.Add(CountOf(entry, convert::kCountAudioBitsPerSample));
        } else if (kind == AudioKind::Mp3) {
            byMpeg.Add(MpegVersionAndLayerOf(entry));
        }
    }

    // The lines of those numbers, which come below the line of the kind.
    [[nodiscard]] std::vector<std::string> NumberLines() const {
        std::vector<std::string> lines = byBitsPerSample.Lines(
            [](std::uint64_t bits) { return Counted(bits, "bit per sample", "bits per sample"); });
        std::ranges::move(byMpeg.Lines([](const MpegVersionAndLayer& mpeg) {
            return "MPEG-" + Number(mpeg.first) + ", layer " + Number(mpeg.second);
        }),
                          std::back_inserter(lines));
        return lines;
    }
};

// The audio files of the entries, counted for the report. Every audio file counts once in `byChannels` and
// once in `bySampleRate`: one that has no such number, a failed one included, counts there as not known.
struct AudioFiles {
    std::map<AudioKind, AudioFilesOfKind> byKind;
    // The ones whose kind the index keeps.
    std::uint64_t checked = 0;
    // The ones that were not read.
    std::uint64_t failed = 0;
    // The other ones, which the identification never gives and only a previous index can keep, so that every
    // audio file counts.
    std::uint64_t withoutKind = 0;
    FilesByValue<std::uint64_t> byChannels;
    FilesByValue<std::uint64_t> bySampleRate;
    std::vector<std::string> warnings;

    void Add(const CacheEntry& entry) {
        if (entry.outcome == CacheOutcome::Failed) {
            ++failed;
        } else if (const std::optional<AudioKind> kind = AudioKindOfEntry(entry)) {
            ++checked;
            byKind[*kind].Add(*kind, entry);
        } else {
            ++withoutKind;
        }
        byChannels.Add(CountOf(entry, convert::kCountAudioChannels));
        bySampleRate.Add(CountOf(entry, convert::kCountAudioSampleRate));
        std::ranges::move(WarningLines(entry), std::back_inserter(warnings));
    }
};

void AddAudioKinds(std::string& text, const AudioFiles& audio) {
    AddLine(text, "The audio files, by kind:");
    for (const AudioKindName& kind : kAudioKindNames) {
        const auto found = audio.byKind.find(kind.kind);
        const AudioFilesOfKind files = found == audio.byKind.end() ? AudioFilesOfKind{} : found->second;
        AddLine(text, "  " + std::string(kind.name) + ": " + Files(files.files));
        for (const std::string& line : files.NumberLines()) {
            AddLine(text, "    " + line);
        }
    }
    std::string all = "  in all: " + Number(audio.checked) + " checked, " + Number(audio.failed) + " failed";
    if (audio.withoutKind > 0) {
        all += ", " + Number(audio.withoutKind) + " without a kind in the index";
    }
    AddLine(text, all);
}

[[nodiscard]] AudioFiles AudioFilesOf(const InstallationCheck& check) {
    AudioFiles audio;
    for (const CacheEntry& entry : check.entries) {
        if (IsAudioFile(entry)) {
            audio.Add(entry);
        }
    }
    return audio;
}

// A line for each folder with audio files, with its hash.
[[nodiscard]] std::vector<std::string> AudioFolderLines(const InstallationCheck& check) {
    std::vector<std::string> lines;
    lines.reserve(check.audioFolders.size());
    for (const app::AudioFolder& folder : check.audioFolders) {
        lines.push_back(folder.name + ": " +
                        (folder.hash ? nexum::core::ToString(*folder.hash)
                                     : "none, because an audio file of the folder was not read"));
    }
    return lines;
}

} // namespace

bool IsAudioCount(const CacheEntry& entry, const nexum::assets::CacheCount& count) {
    return std::ranges::find(kAudioCountNames, std::string_view(count.name)) != kAudioCountNames.end() &&
           IsAudioFile(entry);
}

void AddAudioFiles(std::string& text, const InstallationCheck& check) {
    const AudioFiles audio = AudioFilesOf(check);
    AddAudioKinds(text, audio);
    AddList(text, "The audio files, by channels:", audio.byChannels.Lines([](std::uint64_t channels) {
        return Counted(channels, "channel", "channels");
    }));
    AddList(text, "The audio files, by sample rate:", audio.bySampleRate.Lines([](std::uint64_t rate) {
        return Number(rate) + " Hz";
    }));
    AddList(text, "The warnings of the audio files, by file:", audio.warnings);
    AddList(text, "The hash of each folder with audio files:", AudioFolderLines(check));
}

} // namespace muimport::report
