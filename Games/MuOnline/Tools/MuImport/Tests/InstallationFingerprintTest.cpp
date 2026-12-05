// The fingerprint of an installation (CA-11 of slice 3): the SHA-256 of the paths, the sizes and the times of
// its files and of the paths of the entries not followed, taken without opening any file. Reading the files
// does not change it; a file added, removed or renamed, or with another size or time, does.
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <doctest/doctest.h>

#include "InstallationFolder.hpp"
#include "MuImport/App/Installation.hpp"
#include "MuImport/App/InstallationFingerprint.hpp"
#include "Nexum/Core/Sha256.hpp"
#include "Nexum/Platform/PathStatus.hpp"

namespace {

namespace fs = std::filesystem;

using Bytes = std::vector<std::byte>;
using muimport::app::FingerprintOf;
using muimport::app::InstallationListing;
using muimport::app::ListInstallation;
using muimport::tests::FreshFolder;
using muimport::tests::WriteInstallationFile;
using nexum::core::Sha256Digest;

[[nodiscard]] Sha256Digest Fingerprint(const fs::path& data) {
    const auto listing = ListInstallation(data);
    REQUIRE(listing.has_value());
    const auto fingerprint = FingerprintOf(data, *listing);
    REQUIRE_MESSAGE(fingerprint.has_value(), (fingerprint ? std::string{} : fingerprint.error().message));
    return *fingerprint;
}

// The bytes that the fingerprint hashes, written here apart from it: for each file, "F", its path, a zero,
// and its size and its time in 8 bytes each, little-endian; for each entry not followed, "L", its path and a
// zero.
void AddText(Bytes& bytes, std::string_view text) {
    for (const char letter : text) {
        bytes.push_back(static_cast<std::byte>(letter));
    }
}

void AddNumber(Bytes& bytes, std::uint64_t value) {
    for (int at = 0; at < 8; ++at) {
        bytes.push_back(static_cast<std::byte>((value >> (8 * at)) & 0xFFU));
    }
}

TEST_CASE("[0003-CA-11] the fingerprint is the SHA-256 of each path, with its size and time, in order") {
    const fs::path data = FreshFolder("fingerprint_bytes");
    WriteInstallationFile(data, "a.bmd", Bytes(3, std::byte{1}));
    WriteInstallationFile(data, "Sub/b.txt", Bytes(5, std::byte{2}));
    const InstallationListing listing{.files = {{.path = "Sub/b.txt"}, {.path = "a.bmd"}},
                                      .notFollowed = {"Link"}};

    Bytes expected;
    for (const auto& file : listing.files) {
        const auto status = nexum::platform::ReadPathStatus(data / muimport::tests::Utf8Path(file.path));
        REQUIRE(status.has_value());
        AddText(expected, "F");
        AddText(expected, file.path);
        expected.push_back(std::byte{0});
        AddNumber(expected, status->size);
        AddNumber(expected, static_cast<std::uint64_t>(status->lastChange));
    }
    AddText(expected, "L");
    AddText(expected, "Link");
    expected.push_back(std::byte{0});

    const auto fingerprint = FingerprintOf(data, listing);
    REQUIRE(fingerprint.has_value());
    CHECK(*fingerprint == nexum::core::Sha256Of(expected));
}

TEST_CASE("[0003-CA-11] reading the files keeps the fingerprint, and a file added, removed, renamed, or with "
          "another "
          "size or time changes it") {
    const fs::path data = FreshFolder("fingerprint_changes");
    WriteInstallationFile(data, "Monster/a.bmd", Bytes(3, std::byte{1}));
    WriteInstallationFile(data, "Monster/b.OZJ", Bytes(4, std::byte{2}));
    const fs::path file = data / "Monster" / "a.bmd";
    const auto bTime = fs::last_write_time(data / "Monster" / "b.OZJ");
    const Sha256Digest start = Fingerprint(data);

    const auto listing = ListInstallation(data);
    REQUIRE(listing.has_value());
    for (const auto& each : listing->files) {
        REQUIRE(muimport::app::ReadSourceFile(data / muimport::tests::Utf8Path(each.path), 1024).has_value());
    }
    CHECK(Fingerprint(data) == start);

    std::vector<Sha256Digest> seen{start};
    const auto changed = [&](const char* what) {
        CAPTURE(what);
        const Sha256Digest now = Fingerprint(data);
        for (const Sha256Digest& before : seen) {
            CHECK(now != before);
        }
        seen.push_back(now);
    };
    // The same size and the same bytes, 10 seconds later.
    fs::last_write_time(file, fs::last_write_time(file) + std::chrono::seconds{10});
    changed("another time");
    const auto time = fs::last_write_time(file);
    WriteInstallationFile(data, "Monster/a.bmd", Bytes(4, std::byte{1}));
    fs::last_write_time(file, time);
    changed("another size, with the same time");
    WriteInstallationFile(data, "Monster/c.txt", Bytes(1, std::byte{3}));
    changed("a file added");
    fs::rename(data / "Monster" / "c.txt", data / "Monster" / "d.txt");
    changed("a file renamed");
    fs::remove(data / "Monster" / "b.OZJ");
    changed("a file removed");
    // Without the file added, the installation is as it was after the change of size, and so is its
    // fingerprint.
    WriteInstallationFile(data, "Monster/b.OZJ", Bytes(4, std::byte{2}));
    fs::last_write_time(data / "Monster" / "b.OZJ", bTime);
    fs::remove(data / "Monster" / "d.txt");
    CHECK(Fingerprint(data) == seen[2]);
}

TEST_CASE("[0003-CA-11] a file whose status cannot be read is refused, with its path in the installation") {
    const fs::path data = FreshFolder("fingerprint_gone");
    const InstallationListing listing{.files = {{.path = "Gone.bmd"}}, .notFollowed = {}};
    const auto fingerprint = FingerprintOf(data, listing);
    REQUIRE_FALSE(fingerprint.has_value());
    CHECK(fingerprint.error().message.starts_with(
        "could not read the status of Gone.bmd: the system could not give its status: "));
    CHECK(fingerprint.error().message.find("fingerprint_gone") == std::string::npos);
}

} // namespace
