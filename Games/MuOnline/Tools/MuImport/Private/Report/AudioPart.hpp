#pragma once

// The part of the audio files in the report (the plan of slice 7, "O relatório").

#include <string>

#include "MuImport/App/InstallationCheck.hpp"
#include "Nexum/Assets/CacheIndex.hpp"

namespace muimport::report {

// Whether a count of an entry is one that an audio file keeps in the index: this part shows them all but the
// format of a WAV, which only the warning of another WAV gives.
[[nodiscard]] bool IsAudioCount(const nexum::assets::CacheEntry& entry,
                                const nexum::assets::CacheCount& count);

// How many audio files of each kind, with the bits per sample of each WAV and the version and the layer of
// each MP3; how many of each number of channels and of each sample rate; the warnings of each file, in the
// order of the files; and the hash of each folder with audio files (InstallationCheck::audioFolders).
void AddAudioFiles(std::string& text, const app::InstallationCheck& check);

} // namespace muimport::report
