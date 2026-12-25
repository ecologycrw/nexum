#pragma once

// The files of the proof scenes of the authoring tools, only in the development build: made in the code and
// kept in memory, they reach a tool through the VFS and the workers, as the files of a cache do, so a capture
// runs the code that reads a real cache. It uses no area of the module, so every area may include it
// (areas.txt).

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Core/Result.hpp"

namespace mu {

struct ProofFile {
    // Its path in the cache.
    std::string name;
    std::vector<std::byte> bytes;
};

// A VFS with these files, and nothing else, in memory. Refuses the names that Vfs::Mount refuses, which would
// be an error of the code of the scene.
[[nodiscard]] nexum::core::Result<std::unique_ptr<nexum::assets::Vfs>>
MountProofFiles(std::vector<ProofFile> files);

} // namespace mu
