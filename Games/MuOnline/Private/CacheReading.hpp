#pragma once

// A reading of the cache on a worker, for something that waits for it on the main thread: the ground of a map
// (Mu/Ground), or the list of the maps and the map that was asked for in the map tool (Mu/MapTool). The job
// does not keep what waits for it alive. When that is gone, because the tool closed or another map was asked
// for, a reading that did not start yet is not made, and what a worker already read goes with the job, at the
// next JobSystem::Poll.
//
// It uses no area of the module, so every area may include it (areas.txt).

#include <functional>
#include <memory>
#include <utility>

#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Jobs/JobSystem.hpp"

namespace mu {

template <typename Waiting, typename Value>
class CacheReading final : public nexum::jobs::Job {
public:
    // What the worker does: reads the files of the cache and checks them.
    using Read = std::function<nexum::core::Result<Value>(const nexum::assets::Vfs&)>;
    // What the main thread does with it.
    using Deliver = std::function<void(Waiting&, nexum::core::Result<Value>)>;

    // The job system must stop before `cache` is destroyed.
    CacheReading(const nexum::assets::Vfs& cache, std::weak_ptr<Waiting> waiting, Read read, Deliver deliver)
        : m_cache(cache), m_waiting(std::move(waiting)), m_read(std::move(read)),
          m_deliver(std::move(deliver)) {}

    void Run() override {
        // What waits is never made again once it is gone, so Complete finds it gone too.
        if (!m_waiting.expired()) {
            m_result = m_read(m_cache);
        }
    }

    void Complete() override {
        if (const std::shared_ptr<Waiting> waiting = m_waiting.lock()) {
            m_deliver(*waiting, std::move(m_result));
        }
    }

private:
    const nexum::assets::Vfs& m_cache;
    std::weak_ptr<Waiting> m_waiting;
    Read m_read;
    Deliver m_deliver;
    nexum::core::Result<Value> m_result = nexum::core::MakeError("the reading of the cache did not run");
};

} // namespace mu
