#include "MuImport/App/InstallationCheck.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "MuImport/App/CacheNames.hpp"
#include "MuImport/Convert/ConversionVersion.hpp"
#include "MuImport/Convert/FileConversion.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace muimport::app {

namespace core = nexum::core;
namespace fs = std::filesystem;

namespace {

using nexum::assets::CacheEntry;
using nexum::assets::CacheOutcome;

constexpr std::string_view kSourcePathName = "the path of the file";

// A file of the installation that the importer opens, with the name of its result in the cache.
struct OpenedFile {
    const InstallationFile* file = nullptr;
    convert::SourceKind kind = convert::SourceKind::Model;
    std::string cacheName;
};

[[nodiscard]] CacheEntry Failed(CacheEntry entry, std::string reason) {
    entry.outcome = CacheOutcome::Failed;
    entry.messages.push_back(std::move(reason));
    return entry;
}

// The path of a file in the installation, from its path in UTF-8, which CheckCachePath has accepted.
[[nodiscard]] fs::path NativePath(const std::string& relative) {
    std::u8string text;
    for (const char unit : relative) {
        text.push_back(static_cast<char8_t>(unit));
    }
    return {text};
}

// The reason of a file whose name in the cache the files at `others` give too.
[[nodiscard]] std::string SameNameReason(const std::vector<OpenedFile>& opened, std::size_t at,
                                         const std::vector<std::size_t>& others) {
    std::string reason = "gives the same name in the cache, " + opened[at].cacheName + ", as ";
    for (std::size_t other = 0; other < others.size(); ++other) {
        if (other > 0) {
            reason += other + 1 == others.size() ? " and " : ", ";
        }
        reason += opened[others[other]].file->path;
    }
    return reason;
}

// Reads and converts one file, and keeps of it only what the index would keep: the bytes and the result are
// gone when it returns.
[[nodiscard]] CacheEntry CheckFile(const fs::path& folder, const OpenedFile& opened,
                                   std::optional<std::string> sameName) {
    CacheEntry entry;
    entry.source = opened.file->path;
    if (auto path = nexum::assets::CheckCachePath(entry.source, kSourcePathName); !path) {
        return Failed(std::move(entry), std::move(path.error().message));
    }
    if (sameName) {
        return Failed(std::move(entry), std::move(*sameName));
    }
    auto bytes = ReadSourceFile(folder / NativePath(entry.source), kLargestSourceFile);
    if (!bytes) {
        return Failed(std::move(entry), std::move(bytes.error().message));
    }
    const std::span<const std::byte> file = std::as_bytes(std::span<const char>(*bytes));
    entry.sourceSize = file.size();
    entry.sourceHash = core::Sha256Of(file);

    convert::ConvertedFile converted = convert::ConvertFile(opened.kind, file, entry.sourceHash);
    entry.outcome = converted.outcome;
    entry.messages = std::move(converted.messages);
    if (converted.outcome == CacheOutcome::Converted) {
        entry.resultKind = converted.resultKind;
        entry.result = opened.cacheName;
        entry.resultSize = converted.result.size();
    }
    return entry;
}

// The bytes of the index that the import would write, with the entries whose paths it can keep.
[[nodiscard]] core::Result<std::uint64_t> IndexSize(const std::vector<CacheEntry>& entries) {
    nexum::assets::CacheIndex index{.conversionVersion = convert::kConversionVersion, .entries = {}};
    for (const CacheEntry& entry : entries) {
        if (nexum::assets::CheckCachePath(entry.source, kSourcePathName)) {
            index.entries.push_back(entry);
        }
    }
    const auto bytes = nexum::assets::WriteCacheIndex(index);
    if (!bytes) {
        return core::MakeError("the index of the cache cannot be written: " + bytes.error().message);
    }
    return bytes->size();
}

} // namespace

core::Result<InstallationCheck> CheckInstallation(const fs::path& folder,
                                                  const InstallationListing& listing) {
    InstallationCheck check;
    check.notFollowed = listing.notFollowed;

    std::vector<OpenedFile> opened;
    std::vector<std::string> cacheNames;
    for (const InstallationFile& file : listing.files) {
        if (const auto kind = SourceKindOf(file.path)) {
            cacheNames.push_back(CacheNameOf(file.path, *kind));
            opened.push_back(OpenedFile{.file = &file, .kind = *kind, .cacheName = cacheNames.back()});
        } else {
            ++check.notOpened[ExtensionOf(file.path)];
        }
    }

    const std::vector<std::vector<std::size_t>> sameNames = SameNames(cacheNames);
    for (std::size_t at = 0; at < opened.size(); ++at) {
        std::optional<std::string> sameName;
        if (!sameNames[at].empty()) {
            sameName = SameNameReason(opened, at, sameNames[at]);
        }
        check.entries.push_back(CheckFile(folder, opened[at], std::move(sameName)));
        check.cacheSize += check.entries.back().resultSize;
    }

    const auto indexSize = IndexSize(check.entries);
    if (!indexSize) {
        return tl::unexpected(indexSize.error());
    }
    check.cacheSize += *indexSize;
    return check;
}

} // namespace muimport::app
