#pragma once

// A source of files in memory whose reading of one file waits until the test lets it go on, so a test runs
// frames, asks for something else or closes a tool while a worker reads: the tests of the opening of the
// figures (FigureOpeningTest.cpp), of the list of models (ModelListTest.cpp) and of the map tool
// (MapListTest.cpp and MapOpeningTest.cpp), only in the development build.

#include <atomic>
#include <chrono>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "ViewerSetup.hpp"

namespace gated_source {

// What the test and the source share. It outlives the source.
struct Gate {
    // Whether a worker started reading the file that waits.
    std::atomic<bool> started{false};
    // Whether the test lets that reading go on.
    std::atomic<bool> open{false};
    // How many times a file was read, whichever it was.
    std::atomic<int> reads{0};
};

// The reading of the file `held` waits for the gate to open, at most kPatience. The others do not wait.
class GatedSource final : public nexum::assets::VfsSource {
public:
    using File = viewer_setup::MemorySource::File;

    GatedSource(std::vector<File> files, std::string_view held, Gate& gate)
        : m_source(std::move(files), std::chrono::milliseconds{0}), m_held(held), m_gate(&gate) {}

    [[nodiscard]] std::span<const std::string> Files() const override { return m_source.Files(); }

    [[nodiscard]] nexum::core::Result<std::vector<std::byte>> Read(std::size_t index,
                                                                   std::size_t limit) const override {
        ++m_gate->reads;
        if (m_source.Files()[index] == m_held) {
            m_gate->started = true;
            const nexum::time::MonotonicClock clock;
            while (!m_gate->open && clock.Elapsed() < viewer_setup::kPatience) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }
        return m_source.Read(index, limit);
    }

private:
    viewer_setup::MemorySource m_source;
    std::string m_held;
    Gate* m_gate;
};

} // namespace gated_source
