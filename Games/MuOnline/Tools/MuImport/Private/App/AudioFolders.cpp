#include "MuImport/App/AudioFolders.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"
#include "MuImport/App/CacheNames.hpp"
#include "MuImport/Convert/FileConversion.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace muimport::app {

namespace core = nexum::core;

namespace {

using nexum::assets::CacheEntry;
using nexum::assets::CacheOutcome;

// The text in front of each path, which gives the paths of the copy of the knowledge center.
constexpr std::string_view kDataFolder = "data/";

// An audio file of a folder: its path in small letters, and its entry.
struct AudioLine {
    std::string path;
    const CacheEntry* entry = nullptr;
};

[[nodiscard]] bool IsAudio(const CacheEntry& entry) {
    const std::optional<convert::SourceKind> kind = SourceKindOf(entry.source);
    return kind && convert::AudioExtensionOf(*kind);
}

// The hash of the lines of one folder, and nothing when one of its files was not read.
[[nodiscard]] std::optional<core::Sha256Digest> FolderHash(std::vector<AudioLine>& lines) {
    if (std::ranges::any_of(
            lines, [](const AudioLine& line) { return line.entry->outcome == CacheOutcome::Failed; })) {
        return std::nullopt;
    }
    // The same path in small letters keeps the order of the listing.
    std::ranges::stable_sort(lines, {}, &AudioLine::path);
    core::Sha256 hash;
    for (const AudioLine& line : lines) {
        const std::string text =
            std::string(kDataFolder) + line.path + "\t" + core::ToString(line.entry->sourceHash) + "\n";
        hash.Add(std::as_bytes(std::span(text.data(), text.size())));
    }
    return hash.Value();
}

} // namespace

std::vector<AudioFolder> AudioFoldersOf(std::span<const CacheEntry> entries) {
    std::map<std::string, std::vector<AudioLine>, std::less<>> folders;
    for (const CacheEntry& entry : entries) {
        const std::size_t slash = entry.source.find('/');
        if (slash == std::string::npos || !IsAudio(entry)) {
            continue;
        }
        folders[entry.source.substr(0, slash)].push_back(
            AudioLine{.path = mu::assets::SmallAsciiLetters(entry.source), .entry = &entry});
    }
    std::vector<AudioFolder> found;
    found.reserve(folders.size());
    for (auto& [name, lines] : folders) {
        found.push_back(AudioFolder{.name = name, .hash = FolderHash(lines)});
    }
    return found;
}

} // namespace muimport::app
