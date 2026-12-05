#include "MuImport/App/InstallationFingerprint.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>

#include "Nexum/Platform/PathStatus.hpp"

namespace muimport::app {

namespace core = nexum::core;
namespace fs = std::filesystem;

namespace {

// What each entry starts with: a file, with its size and time, or an entry that is not followed.
constexpr std::byte kFileMark{'F'};
constexpr std::byte kNotFollowedMark{'L'};

void AddMark(core::Sha256& hash, std::byte mark) {
    hash.Add(std::span(&mark, 1));
}

// A path, and a zero after it, which no path has: so two lists of paths never give the same bytes.
void AddPath(core::Sha256& hash, std::string_view path) {
    hash.Add(std::as_bytes(std::span(path.data(), path.size())));
    AddMark(hash, std::byte{0});
}

// A number in 8 bytes, little-endian.
void AddNumber(core::Sha256& hash, std::uint64_t value) {
    std::array<std::byte, 8> bytes{};
    for (std::byte& byte : bytes) {
        byte = static_cast<std::byte>(value & 0xFFU);
        value >>= 8U;
    }
    hash.Add(bytes);
}

} // namespace

core::Result<core::Sha256Digest> FingerprintOf(const fs::path& folder, const InstallationListing& listing) {
    core::Sha256 hash;
    for (const InstallationFile& file : listing.files) {
        const auto status = nexum::platform::ReadPathStatus(InstallationPath(folder, file.path));
        if (!status) {
            return core::MakeError("could not read the status of " + file.path + ": " +
                                   status.error().message);
        }
        AddMark(hash, kFileMark);
        AddPath(hash, file.path);
        AddNumber(hash, status->size);
        AddNumber(hash, static_cast<std::uint64_t>(status->lastChange));
    }
    for (const std::string& entry : listing.notFollowed) {
        AddMark(hash, kNotFollowedMark);
        AddPath(hash, entry);
    }
    return hash.Value();
}

} // namespace muimport::app
