#pragma once

// The models of the cache that the panel Models lists (the plan of slice 5, "A lista dos modelos"), only in
// the development build. A worker reads the index of the cache (cache.nxindex) through the VFS and checks it
// whole (nexum::assets::ParseCacheIndex), so the frame never waits for the disk (INV-06) and a list never
// comes from an index that is not valid (INV-12). The models are the converted entries whose result is a
// model, each with the name that --model takes for its path (mu::assets::ModelNameOfPath), in the order of
// the bytes of their names.

#include <cstdint>
#include <memory>
#include <span>
#include <string>

#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Jobs/JobSystem.hpp"

namespace mu::viewer {

enum class ModelListState : std::uint8_t {
    // A worker reads the index, or the job system did not complete its job yet (JobSystem::Poll).
    Reading,
    // The names are in the list, which may be empty.
    Listed,
    // The index could not be read, or it is not valid: the list has no name, and the reason says why.
    Refused,
    // No cache is open, as in the capture of the proof scene of the viewer with its tools, whose puppet is in
    // no cache (CA-15 of slice 5): the list has no name, and nothing is read.
    NoCache,
};

class ModelList {
public:
    // Gives the reading of the index of `cache` to a worker of `jobs`. The list is there once the job system
    // completes the job, at a JobSystem::Poll of the main thread, such as the one of ModelViewer::Frame,
    // which then writes to `log` how many models the list has, or why it has none: the index is missing or
    // cannot be read, it is not valid, or the job system refused the job, which leaves the list Refused at
    // once. Without a cache (null), the list is NoCache at once, and says so in `log`. The job system must
    // stop before the VFS of the cache is destroyed, because a worker may still be reading it; the list
    // itself may go before its job completes. `log` must outlive the job system.
    ModelList(nexum::jobs::JobSystem& jobs, const nexum::assets::Vfs* cache, nexum::debug::Logger& log);
    ModelList(const ModelList&) = delete;
    ModelList& operator=(const ModelList&) = delete;
    ModelList(ModelList&&) = delete;
    ModelList& operator=(ModelList&&) = delete;
    ~ModelList();

    [[nodiscard]] ModelListState State() const noexcept;
    // The names of the models, as --model takes them, in the order of their bytes; none unless Listed.
    [[nodiscard]] std::span<const std::string> Names() const noexcept;
    // Why the list has no name; empty unless Refused.
    [[nodiscard]] const std::string& Refusal() const noexcept;

    // Where the job puts what it read; only ModelList.cpp knows it.
    struct Shelf;

private:
    // Shared with the job, so a list destroyed before its job completes leaves the result to nobody, and
    // nothing points to a list that is gone, as with the mailbox of nexum::asset_loading::ModelLoader.
    std::shared_ptr<Shelf> m_shelf;
};

} // namespace mu::viewer
