#pragma once

// A source of the VFS with the files of a test in memory, for the tests that read a cache on a worker, in
// both builds.

#include <chrono>
#include <cstddef>
#include <span>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "ViewerTestCache.hpp"

namespace memory_source {

// Longer than any test waits for a worker that works.
inline constexpr nexum::time::Seconds kPatience{60.0};

// The reading of each model waits `delay`.
class MemorySource final : public nexum::assets::VfsSource {
public:
    using File = viewer_test_cache::CacheFile;

    MemorySource(std::vector<File> files, std::chrono::milliseconds delay)
        : m_files(std::move(files)), m_delay(delay) {
        for (const File& file : m_files) {
            m_names.push_back(file.name);
        }
    }

    [[nodiscard]] std::span<const std::string> Files() const override { return m_names; }

    [[nodiscard]] nexum::core::Result<std::vector<std::byte>> Read(std::size_t index,
                                                                   std::size_t limit) const override {
        const File& file = m_files.at(index);
        if (file.name.starts_with("models/")) {
            std::this_thread::sleep_for(m_delay);
        }
        if (file.bytes.size() > limit) {
            return nexum::core::MakeError("the test file is larger than the limit");
        }
        return file.bytes;
    }

private:
    std::vector<File> m_files;
    std::vector<std::string> m_names;
    std::chrono::milliseconds m_delay;
};

} // namespace memory_source
