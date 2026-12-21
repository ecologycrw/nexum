// The hash of each folder with audio files right below the data folder (CA-09 of slice 7), with the rule of
// the spec of the sounds of the knowledge center ("Vetores dos áudios"): the folder of the plan of slice 7
// ("Suficiência das descrições") gives b7430f6b…, and the other hashes come from an account of its own in
// Python, from the rule alone (the commit of T21 of slice 7).

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <doctest/doctest.h>

#include "MuImport/App/AudioFolders.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace {

using muimport::app::AudioFolder;
using muimport::app::AudioFoldersOf;
using nexum::assets::CacheEntry;
using nexum::assets::CacheOutcome;

// The hash of the folder of the plan: data/sound/a.wav with the byte "a" and data/sound/b.wav with the byte
// "b".
constexpr std::string_view kPlanFolder = "b7430f6b5efd3dc49be40deeb7fcc7001a0a96475667d61d3f60ffd5afca53be";

// The entry of a file that was read and checked, whose content is the text `content`.
[[nodiscard]] CacheEntry Read(const std::string& source, std::string_view content) {
    CacheEntry entry;
    entry.source = source;
    entry.sourceSize = content.size();
    entry.sourceHash = nexum::core::Sha256Of(std::as_bytes(std::span(content.data(), content.size())));
    entry.outcome = CacheOutcome::Checked;
    return entry;
}

// The entry of a file that was not read: it failed, with the size 0 and a SHA-256 of zeros.
[[nodiscard]] CacheEntry NotRead(const std::string& source) {
    CacheEntry entry;
    entry.source = source;
    entry.outcome = CacheOutcome::Failed;
    entry.messages.emplace_back("cannot be read");
    return entry;
}

// The name and the hash of each folder, in small hexadecimal digits, or "none".
[[nodiscard]] std::vector<std::string> Described(const std::vector<AudioFolder>& folders) {
    std::vector<std::string> lines;
    for (const AudioFolder& folder : folders) {
        lines.push_back(folder.name + " " + (folder.hash ? nexum::core::ToString(*folder.hash) : "none"));
    }
    return lines;
}

TEST_CASE("[0007-CA-09] the hash of the folder of the plan is the one of the rule of the knowledge center, "
          "with the paths in small letters and in the order of their bytes") {
    CHECK(Described(
              AudioFoldersOf(std::vector<CacheEntry>{Read("sound/a.wav", "a"), Read("sound/b.wav", "b")})) ==
          std::vector<std::string>{"sound " + std::string(kPlanFolder)});
    // The listing gives B.WAV before a.wav, in the order of the bytes, and the hash puts them in the order of
    // their paths in small letters. The folder keeps the name of the installation.
    CHECK(Described(
              AudioFoldersOf(std::vector<CacheEntry>{Read("Sound/B.WAV", "b"), Read("Sound/a.wav", "a")})) ==
          std::vector<std::string>{"Sound " + std::string(kPlanFolder)});
}

TEST_CASE("[0007-CA-09] each folder right below the data folder has the audio files at any depth in it, and "
          "only the audio files") {
    const std::vector<CacheEntry> entries{
        Read("Interface/Two.OZT", "t"), Read("Music/Deep/Sub/x.OGG", "x"), Read("Music/Theme.mp3", "m"),
        Read("Sound/Monster.bmd", "z"), Read("Sound/a.wav", "a"),          Read("Sound/b.wav", "b"),
        Read("Top.ogg", "o"),           Read("effects/a.wav", "a"),
    };
    // The folders in the order of the bytes of their names, so "effects" comes after "Sound"; the folder
    // without audio files and the audio file right in the data folder are in none.
    CHECK(
        Described(AudioFoldersOf(entries)) ==
        std::vector<std::string>{"Music fed2c297df2d24282ac9d4e1086b9664201683b266beb9b7396246d2d3262b34",
                                 "Sound " + std::string(kPlanFolder),
                                 "effects a047bb2420e5814c6222be0e1a45ea12d4fea8b907a11392131827ec31c9ae58"});
    CHECK(AudioFoldersOf(std::vector<CacheEntry>{Read("Top.ogg", "o"), Read("Interface/Two.OZT", "t")})
              .empty());
}

TEST_CASE(
    "[0007-CA-09] a folder with an audio file that was not read has no hash, and the other folders keep "
    "theirs") {
    const std::vector<CacheEntry> entries{
        NotRead("Music/Broken.bmd"),
        Read("Music/Theme.mp3", "m"),
        Read("Sound/a.wav", "a"),
        NotRead("Sound/b.wav"),
    };
    CHECK(Described(AudioFoldersOf(entries)) ==
          std::vector<std::string>{"Music a2ec3135c81a7330afeafc7e2acc9835d75d4f2966c940a911c26196a66854ba",
                                   "Sound none"});
}

} // namespace
