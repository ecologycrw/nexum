#pragma once

// The fingerprint of an installation (the plan of slice 3, item 10, and CA-11): what the commands compare at
// their start and at their end to prove that the installation did not change. It is the SHA-256 of the path
// of each file, with its size and the time of its last change, and of the path of each entry that the listing
// does not follow, in the order of the listing. No file is opened for it. A file added, removed or renamed,
// or with another size or time, changes it; reading a file does not.

#include <filesystem>

#include "MuImport/App/Installation.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace muimport::app {

// The fingerprint of `listing`, which ListInstallation gave for `folder`. Refuses, with the path in the
// installation and the reason of the system, a file whose status cannot be read, such as one that is gone.
[[nodiscard]] nexum::core::Result<nexum::core::Sha256Digest>
FingerprintOf(const std::filesystem::path& folder, const InstallationListing& listing);

} // namespace muimport::app
