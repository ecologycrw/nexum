#include "SourceFiles.hpp"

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
#include "MuImport/Formats/Attributes/AttributeFile.hpp"
#include "MuImport/Formats/Table/TableCheck.hpp"
#include "MuImport/Formats/Table/TableProfile.hpp"
#include "Nexum/Core/Assert.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace muimport::app {

namespace core = nexum::core;
namespace fs = std::filesystem;

namespace {

using nexum::assets::CacheEntry;
using nexum::assets::CacheOutcome;

constexpr std::string_view kSourcePathName = "the path of the file";

[[nodiscard]] SourceRead Failed(CacheEntry entry, std::string reason) {
    entry.outcome = CacheOutcome::Failed;
    entry.messages.push_back(std::move(reason));
    return SourceRead{.entry = std::move(entry), .bytes = std::nullopt};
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

// The entry of a table, from its check, or the conversion of any other file: the one of the attributes of a
// map with the two numbers of its path, and the one of the ground of a map with its number.
[[nodiscard]] convert::ConvertedFile ReadingOf(const OpenedFile& opened, std::span<const std::byte> bytes,
                                               const std::optional<formats::TableCheck>& table,
                                               const core::Sha256Digest& hash) {
    if (opened.kind == convert::SourceKind::Table) {
        NEXUM_ASSERT(table.has_value());
        return convert::CheckedTableFile(*table);
    }
    if (opened.kind == convert::SourceKind::Attributes) {
        const std::optional<formats::AttributeFileNumbers> numbers =
            AttributeFileNumbersOf(opened.file->path);
        NEXUM_ASSERT(numbers.has_value());
        return convert::ConvertAttributeFile(bytes, *numbers, hash);
    }
    if (opened.kind == convert::SourceKind::Ground) {
        const std::optional<std::uint32_t> number = GroundFileNumberOf(opened.file->path);
        NEXUM_ASSERT(number.has_value());
        return convert::ConvertGroundFile(bytes, *number, hash);
    }
    return convert::ConvertFile(opened.kind, bytes, hash);
}

} // namespace

SortedFiles SortFiles(const InstallationListing& listing) {
    SortedFiles sorted;
    std::vector<std::string> cacheNames;
    for (const InstallationFile& file : listing.files) {
        if (const auto kind = SourceKindOf(file.path)) {
            cacheNames.push_back(CacheNameOf(file.path, *kind));
            sorted.opened.push_back(
                OpenedFile{.file = &file, .kind = *kind, .cacheName = cacheNames.back(), .sameName = {}});
        } else {
            ++sorted.notOpened[ExtensionOf(file.path)];
        }
    }
    const std::vector<std::vector<std::size_t>> sameNames = SameNames(cacheNames);
    for (std::size_t at = 0; at < sorted.opened.size(); ++at) {
        if (!sameNames[at].empty()) {
            sorted.opened[at].sameName = SameNameReason(sorted.opened, at, sameNames[at]);
        }
    }
    return sorted;
}

SourceRead ReadOpenedFile(const fs::path& folder, const OpenedFile& opened) {
    CacheEntry entry;
    entry.source = opened.file->path;
    if (auto path = nexum::assets::CheckCachePath(entry.source, kSourcePathName); !path) {
        return Failed(std::move(entry), std::move(path.error().message));
    }
    if (opened.sameName) {
        return Failed(std::move(entry), *opened.sameName);
    }
    auto bytes = ReadSourceFile(InstallationPath(folder, entry.source), kLargestSourceFile);
    if (!bytes) {
        return Failed(std::move(entry), std::move(bytes.error().message));
    }
    const std::span<const std::byte> file = std::as_bytes(std::span<const char>(*bytes));
    entry.sourceSize = file.size();
    entry.sourceHash = core::Sha256Of(file);
    return SourceRead{.entry = std::move(entry), .bytes = std::move(*bytes)};
}

std::optional<formats::TableCheck> CheckSourceTable(const OpenedFile& opened, std::span<const char> bytes) {
    if (opened.kind != convert::SourceKind::Table) {
        return std::nullopt;
    }
    const std::optional<formats::TableIdentity> table = formats::TableIdentityOf(opened.file->path);
    NEXUM_ASSERT(table.has_value());
    return formats::CheckTable(std::as_bytes(bytes), table->profile);
}

convert::ConvertedFile ConvertSource(const OpenedFile& opened, std::span<const char> bytes,
                                     const std::optional<formats::TableCheck>& table, CacheEntry& entry) {
    convert::ConvertedFile converted = ReadingOf(opened, std::as_bytes(bytes), table, entry.sourceHash);
    entry.outcome = converted.outcome;
    entry.messages = std::move(converted.messages);
    converted.messages.clear();
    entry.counts = std::move(converted.counts);
    converted.counts.clear();
    if (converted.outcome == CacheOutcome::Converted) {
        entry.resultKind = converted.resultKind;
        entry.result = opened.cacheName;
        entry.resultSize = converted.result.size();
    }
    return converted;
}

nexum::assets::CacheIndex IndexOf(const std::vector<CacheEntry>& entries) {
    nexum::assets::CacheIndex index{.conversionVersion = convert::kConversionVersion, .entries = {}};
    for (const CacheEntry& entry : entries) {
        if (nexum::assets::CheckCachePath(entry.source, kSourcePathName)) {
            index.entries.push_back(entry);
        }
    }
    return index;
}

} // namespace muimport::app
