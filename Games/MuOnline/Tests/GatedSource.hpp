#pragma once

// A source of files in memory whose reading of one file waits until the test lets it go on, so a test runs
// frames, asks for something else or closes a tool while a worker reads: the tests of the loading of the
// ground of a map (GroundLoadingTest.cpp), in both builds, and, only in the development build, the ones of
// the opening of the figures (FigureOpeningTest.cpp), of the list of models (ModelListTest.cpp) and of the
// map tool (MapListTest.cpp and MapOpeningTest.cpp).

#include <atomic>
#include <chrono>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "MemorySource.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Time/MonotonicClock.hpp"

namespace gated_source {

// What the test and the source share. It outlives the source.
struct Gate {
    // Whether a worker started reading the file that waits.
    std::atomic<bool> started{false};
    // Whether the test lets that reading go on.
    std::atomic<bool> open{false};
    // How many times a file was read, whichever it was.
    std::atomic<int> reads{0};
    // How many of them were on the thread that made the gate, which is the one of the frames of the test.
    std::atomic<int> readsOnThisThread{0};
    std::thread::id thisThread = std::this_thread::get_id();
};

// The reading of the file `held` waits for the gate to open, at most kPatience. The others do not wait.
class GatedSource final : public nexum::assets::VfsSource {
public:
    using File = memory_source::MemorySource::File;

    GatedSource(std::vector<File> files, std::string_view held, Gate& gate)
        : m_source(std::move(files), std::chrono::milliseconds{0}), m_held(held), m_gate(&gate) {}

    [[nodiscard]] std::span<const std::string> Files() const override { return m_source.Files(); }

    [[nodiscard]] nexum::core::Result<std::vector<std::byte>> Read(std::size_t index,
                                                                   std::size_t limit) const override {
        ++m_gate->reads;
        if (std::this_thread::get_id() == m_gate->thisThread) {
            ++m_gate->readsOnThisThread;
        }
        if (m_source.Files()[index] == m_held) {
            m_gate->started = true;
            const nexum::time::MonotonicClock clock;
            while (!m_gate->open && clock.Elapsed() < memory_source::kPatience) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }
        return m_source.Read(index, limit);
    }

private:
    memory_source::MemorySource m_source;
    std::string m_held;
    Gate* m_gate;
};

} // namespace gated_source
