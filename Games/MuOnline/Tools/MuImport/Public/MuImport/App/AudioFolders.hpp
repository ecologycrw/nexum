#pragma once

// The hash of each folder with audio files right below the data folder (CA-09 of slice 7, the plan of slice
// 7, "Os áudios no muimport", with the rule of the spec of the sounds of the knowledge center, "Vetores dos
// áudios"). It tells whether the audio files of a folder are the ones of the copy that the knowledge center
// measured, and no other installation has to give the same.

#include <optional>
#include <span>
#include <string>
#include <vector>

#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace muimport::app {

struct AudioFolder {
    // The name of the folder right below the data folder, as the installation writes it.
    std::string name;
    // The SHA-256 of a text in UTF-8 with one line for each audio file of the folder, at any depth: "data/",
    // its path with the ASCII letters in small letters, a TAB, its SHA-256 in small hexadecimal digits and
    // the end of line LF, with the lines in the order of the bytes of the paths in small letters. "data/" in
    // front gives the paths of the copy of the knowledge center. Nothing when an audio file of the folder was
    // not read, and so has no SHA-256.
    std::optional<nexum::core::Sha256Digest> hash;

    friend bool operator==(const AudioFolder&, const AudioFolder&) = default;
};

// The folders of the audio files among `entries`, which are the files that the importer opened, each audio
// file known by its path (SourceKindOf), with the size and the SHA-256 that its reading gave. In the order of
// the bytes of their names. An audio file right in the data folder is in none, and an entry that failed was
// not read. The index keeps the path and the SHA-256 of each entry, so a kept entry gives the same lines as
// a file read again.
[[nodiscard]] std::vector<AudioFolder> AudioFoldersOf(std::span<const nexum::assets::CacheEntry> entries);

} // namespace muimport::app
