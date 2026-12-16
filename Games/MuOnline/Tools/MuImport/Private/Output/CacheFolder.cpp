#include "MuImport/Output/CacheFolder.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "Nexum/Platform/FileBytes.hpp"
#include "Nexum/Platform/PathStatus.hpp"

namespace muimport::output {

namespace core = nexum::core;
namespace fs = std::filesystem;

namespace {

using NativeText = fs::path::string_type;

// What the dev does when the index cannot be used: the import never changes a cache without a valid index.
constexpr std::string_view kStartAgain =
    "; to start the cache again, delete its folder or choose another one";

// The path of a result from its text in UTF-8, which CheckCachePath has accepted.
[[nodiscard]] fs::path NativePath(std::string_view relative) {
    std::u8string text;
    for (const char unit : relative) {
        text.push_back(static_cast<char8_t>(unit));
    }
    return {text};
}

// The path made absolute, with every link of the parts that exist resolved; the parts that do not exist yet
// follow as they are. `what` names the path in the reason.
[[nodiscard]] core::Result<fs::path> Resolved(const fs::path& path, const std::string& what) {
    std::error_code error;
    const fs::path absolute = fs::absolute(path, error);
    if (error) {
        return core::MakeError("could not resolve " + what + ": " + error.message());
    }
    fs::path resolved = fs::weakly_canonical(absolute, error);
    if (error) {
        return core::MakeError("could not resolve " + what + ": " + error.message());
    }
    return resolved;
}

// The parts of a resolved path, as the system writes them, for the comparisons. With `ignoreCase`, the ASCII
// capitals become small letters.
[[nodiscard]] std::vector<NativeText> PartsOf(const fs::path& path, bool ignoreCase) {
    std::vector<NativeText> parts;
    for (const fs::path& part : path) {
        NativeText text = part.native();
        if (text.empty()) {
            continue;
        }
        if (ignoreCase) {
            for (fs::path::value_type& unit : text) {
                if (unit >= 'A' && unit <= 'Z') {
                    unit = static_cast<fs::path::value_type>(unit - 'A' + 'a');
                }
            }
        }
        parts.push_back(std::move(text));
    }
    return parts;
}

// Whether `inner` is `outer` or a path inside it.
[[nodiscard]] bool IsWithin(const std::vector<NativeText>& inner, const std::vector<NativeText>& outer) {
    return inner.size() >= outer.size() && std::ranges::equal(outer, std::span(inner).first(outer.size()));
}

// Removes a file or a link in the cache. Nothing happens when it does not exist; a folder is refused.
[[nodiscard]] core::Result<void> RemoveFile(const fs::path& file, const std::string& what) {
    std::error_code error;
    const fs::file_type type = fs::symlink_status(file, error).type();
    if (type == fs::file_type::not_found) {
        return {};
    }
    if (error) {
        return core::MakeError("could not read the kind of " + what + ": " + error.message());
    }
    if (type == fs::file_type::directory) {
        return core::MakeError(what + " is a folder, and the importer removes only files");
    }
    if (!fs::remove(file, error) && error) {
        return core::MakeError("could not remove " + what + ": " + error.message());
    }
    return {};
}

} // namespace

core::Result<CacheFolder> CacheFolder::Check(const fs::path& installation, const fs::path& cache) {
    std::error_code error;
    const fs::file_type type = fs::status(cache, error).type();
    if (type != fs::file_type::not_found) {
        if (error) {
            return core::MakeError("could not open the folder of the cache: " + error.message());
        }
        if (type != fs::file_type::directory) {
            return core::MakeError("the cache is not a folder");
        }
    }
    const auto source = Resolved(installation, "the folder of the installation");
    if (!source) {
        return tl::unexpected(source.error());
    }
    auto folder = Resolved(cache, "the folder of the cache");
    if (!folder) {
        return tl::unexpected(folder.error());
    }
    const std::vector<NativeText> sourceParts = PartsOf(*source, true);
    const std::vector<NativeText> cacheParts = PartsOf(*folder, true);
    if (IsWithin(cacheParts, sourceParts)) {
        return core::MakeError(
            "the cache is the folder of the installation or is inside it, and the importer "
            "never writes in the installation");
    }
    if (IsWithin(sourceParts, cacheParts)) {
        return core::MakeError(
            "the cache holds the folder of the installation, and the importer never writes "
            "in the installation");
    }
    return CacheFolder(std::move(*folder));
}

core::Result<CacheFolder> CacheFolder::Open(const fs::path& cache) {
    std::error_code error;
    const fs::file_type type = fs::status(cache, error).type();
    if (type == fs::file_type::not_found) {
        return core::MakeError("the folder of the cache does not exist");
    }
    if (error) {
        return core::MakeError("could not open the folder of the cache: " + error.message());
    }
    if (type != fs::file_type::directory) {
        return core::MakeError("the cache is not a folder");
    }
    fs::path resolved = fs::canonical(cache, error);
    if (error) {
        return core::MakeError("could not resolve the folder of the cache: " + error.message());
    }
    return CacheFolder(std::move(resolved));
}

core::Result<void> CacheFolder::CheckOutside(const fs::path& file) const {
    // The file itself is resolved too: writing it follows a link in its place.
    const auto resolved = Resolved(file, "the file of the glTF");
    if (!resolved) {
        return tl::unexpected(resolved.error());
    }
    if (IsWithin(PartsOf(*resolved, true), PartsOf(m_folder, true))) {
        return core::MakeError(
            "the file of the glTF would be inside the cache, which only the import writes");
    }
    return {};
}

core::Result<std::optional<std::vector<std::byte>>> CacheFolder::ReadResult(std::string_view result,
                                                                            std::size_t largest) const {
    const auto path = PathOf(result);
    if (!path) {
        return tl::unexpected(path.error());
    }
    const std::string what = "the result " + std::string(result);
    std::error_code error;
    const fs::file_type type = fs::symlink_status(*path, error).type();
    if (type == fs::file_type::not_found) {
        return std::optional<std::vector<std::byte>>{};
    }
    if (error) {
        return core::MakeError("could not read the kind of " + what + ": " + error.message());
    }
    if (type != fs::file_type::regular) {
        return core::MakeError(what + " is not a file, and the export reads only files");
    }
    auto bytes = nexum::platform::ReadFileBytes(*path, largest);
    if (!bytes) {
        return core::MakeError("could not read " + what + ": " + bytes.error().message);
    }
    return std::optional(std::move(*bytes));
}

core::Result<void> CacheFolder::Create() {
    std::error_code error;
    fs::create_directories(m_folder, error);
    if (error) {
        return core::MakeError("could not create the folder of the cache: " + error.message());
    }
    fs::path resolved = fs::canonical(m_folder, error);
    if (error) {
        return core::MakeError("could not resolve the folder of the cache: " + error.message());
    }
    m_folder = std::move(resolved);
    return {};
}

core::Result<std::optional<nexum::assets::CacheIndex>> CacheFolder::ReadIndex() const {
    const fs::path file = m_folder / kCacheIndexName;
    std::error_code error;
    const fs::file_type type = fs::symlink_status(file, error).type();
    if (type == fs::file_type::not_found) {
        return std::nullopt;
    }
    if (error) {
        return core::MakeError("could not read the kind of the index of the cache: " + error.message());
    }
    // A link is not followed: it could point outside the cache, or to something that never ends.
    if (type != fs::file_type::regular) {
        return core::MakeError("the index of the cache is not a file, and the importer reads only files" +
                               std::string(kStartAgain));
    }
    const auto bytes = nexum::platform::ReadFileBytes(file, nexum::assets::kLargestCacheIndex);
    if (!bytes) {
        return core::MakeError("could not read the index of the cache: " + bytes.error().message);
    }
    auto index = nexum::assets::ParseCacheIndex(*bytes);
    if (!index) {
        return core::MakeError("the index of the cache is not valid: " + index.error().message +
                               std::string(kStartAgain));
    }
    return std::optional(std::move(*index));
}

core::Result<fs::path> CacheFolder::PathOf(std::string_view result) const {
    const fs::path path = m_folder / NativePath(result);
    const std::string name(result);
    const auto folder = Resolved(path.parent_path(), "the folder of the result " + name);
    if (!folder) {
        return tl::unexpected(folder.error());
    }
    if (!IsWithin(PartsOf(*folder, false), PartsOf(m_folder, false))) {
        return core::MakeError("the result " + name +
                               " is not inside the folder of the cache after the links of its folders are "
                               "resolved");
    }
    return *folder / path.filename();
}

bool CacheFolder::HasResult(std::string_view result, std::uint64_t size) const {
    const auto path = PathOf(result);
    if (!path) {
        return false;
    }
    std::error_code error;
    if (fs::symlink_status(*path, error).type() != fs::file_type::regular) {
        return false;
    }
    const auto status = nexum::platform::ReadPathStatus(*path);
    return status && status->kind == nexum::platform::PathKind::File && status->size == size;
}

core::Result<std::vector<std::byte>> CacheFolder::ReadResultStart(std::string_view result,
                                                                  std::size_t count) const {
    const auto path = PathOf(result);
    if (!path) {
        return tl::unexpected(path.error());
    }
    const std::string what = "the result " + std::string(result);
    std::error_code error;
    const fs::file_type type = fs::symlink_status(*path, error).type();
    if (type == fs::file_type::not_found) {
        return core::MakeError(what + " does not exist");
    }
    if (error) {
        return core::MakeError("could not read the kind of " + what + ": " + error.message());
    }
    if (type != fs::file_type::regular) {
        return core::MakeError(what + " is not a file, and the importer reads only files");
    }
    auto bytes = nexum::platform::ReadFileStart(*path, count);
    if (!bytes) {
        return core::MakeError("could not read " + what + ": " + bytes.error().message);
    }
    return std::move(*bytes);
}

core::Result<void> CacheFolder::WriteResult(std::string_view result, std::span<const std::byte> bytes) const {
    const auto path = PathOf(result);
    if (!path) {
        return tl::unexpected(path.error());
    }
    const std::string what = "the result " + std::string(result);
    std::error_code error;
    fs::create_directories(path->parent_path(), error);
    if (error) {
        return core::MakeError("could not create the folder of " + what + ": " + error.message());
    }
    if (auto removed = RemoveFile(*path, what); !removed) {
        return removed;
    }
    return nexum::platform::WriteFileBytes(*path, bytes);
}

core::Result<void> CacheFolder::RemoveResult(std::string_view result) const {
    const auto path = PathOf(result);
    if (!path) {
        return tl::unexpected(path.error());
    }
    return RemoveFile(*path, "the result " + std::string(result));
}

// The platform writes the index through the new file next to it.
static_assert(kNewCacheIndexName.size() == kCacheIndexName.size() + nexum::platform::kNewFileEnding.size() &&
              kNewCacheIndexName.starts_with(kCacheIndexName) &&
              kNewCacheIndexName.ends_with(nexum::platform::kNewFileEnding));

core::Result<void> CacheFolder::WriteIndex(std::span<const std::byte> bytes) const {
    // A link in the place of the new index is removed, never followed, as for a result.
    if (auto removed = RemoveFile(m_folder / kNewCacheIndexName, "the new index of the cache"); !removed) {
        return removed;
    }
    return nexum::platform::ReplaceFileBytes(m_folder / kCacheIndexName, bytes);
}

core::Result<void> CacheFolder::WriteReport(std::string_view text) const {
    const fs::path file = m_folder / kImportReportName;
    if (auto removed = RemoveFile(file, "the report of the import"); !removed) {
        return removed;
    }
    return nexum::platform::WriteFileBytes(file, std::as_bytes(std::span(text.data(), text.size())));
}

} // namespace muimport::output
