#include "Mu/Viewer/ModelList.hpp"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Core/Result.hpp"

namespace mu::viewer {

namespace core = nexum::core;

namespace {

constexpr nexum::debug::LogCategory kViewerCategory{"viewer"};

// What a worker read of the index: the names of the models, and the paths of the models whose names --model
// does not take, which the list leaves out.
struct ReadNames {
    std::vector<std::string> names;
    std::vector<std::string> leftOut;
};

// "1 model" or "2 models".
[[nodiscard]] std::string Models(std::size_t count) {
    return std::to_string(count) + (count == 1 ? " model" : " models");
}

// The work of the worker: reads the index and checks it, and keeps the names of its models.
[[nodiscard]] core::Result<ReadNames> ReadModelNames(const nexum::assets::Vfs& vfs) {
    const std::string index(nexum::assets::kCacheIndexName);
    auto bytes = vfs.Read(index, nexum::assets::kLargestCacheIndex);
    if (!bytes) {
        return core::MakeError("could not read " + index + ": " + bytes.error().message);
    }
    auto parsed = nexum::assets::ParseCacheIndex(*bytes);
    if (!parsed) {
        return core::MakeError(index + " is not valid: " + parsed.error().message);
    }
    ReadNames read;
    for (const nexum::assets::CacheEntry& entry : parsed->entries) {
        if (entry.outcome != nexum::assets::CacheOutcome::Converted ||
            entry.resultKind != nexum::assets::CacheResultKind::Model) {
            continue;
        }
        if (const std::optional<std::string_view> name = assets::ModelNameOfPath(entry.result)) {
            read.names.emplace_back(*name);
        } else {
            read.leftOut.push_back(entry.result);
        }
    }
    std::ranges::sort(read.names);
    return read;
}

} // namespace

struct ModelList::Shelf {
    nexum::debug::Logger* log = nullptr;
    ModelListState state = ModelListState::Reading;
    std::vector<std::string> names;
    std::string refusal;

    void Refuse(std::string reason) {
        log->Warning(kViewerCategory, "the list of models is empty: " + reason);
        refusal = std::move(reason);
        state = ModelListState::Refused;
    }

    void List(ReadNames read) {
        log->Info(kViewerCategory, "the list of models has " + Models(read.names.size()) + ", read from " +
                                       std::string(nexum::assets::kCacheIndexName));
        if (!read.leftOut.empty()) {
            const bool one = read.leftOut.size() == 1;
            log->Warning(kViewerCategory, "the list of models leaves out " + Models(read.leftOut.size()) +
                                              " of " + std::string(nexum::assets::kCacheIndexName) +
                                              ", because --model takes no name for " +
                                              (one ? "its path: " : "their paths, such as ") +
                                              read.leftOut.front());
        }
        names = std::move(read.names);
        state = ModelListState::Listed;
    }
};

namespace {

class ReadIndexJob final : public nexum::jobs::Job {
public:
    ReadIndexJob(const nexum::assets::Vfs& vfs, std::shared_ptr<ModelList::Shelf> shelf)
        : m_vfs(vfs), m_shelf(std::move(shelf)) {}

    void Run() override { m_result = ReadModelNames(m_vfs); }

    void Complete() override {
        if (m_result) {
            m_shelf->List(std::move(*m_result));
        } else {
            m_shelf->Refuse(std::move(m_result.error().message));
        }
    }

private:
    const nexum::assets::Vfs& m_vfs;
    std::shared_ptr<ModelList::Shelf> m_shelf;
    core::Result<ReadNames> m_result = core::MakeError("the reading of the index did not run");
};

} // namespace

ModelList::ModelList(nexum::jobs::JobSystem& jobs, const nexum::assets::Vfs* cache, nexum::debug::Logger& log)
    : m_shelf(std::make_shared<Shelf>()) {
    m_shelf->log = &log;
    if (cache == nullptr) {
        log.Info(kViewerCategory, "the list of models is empty: no cache is open");
        m_shelf->state = ModelListState::NoCache;
        return;
    }
    if (auto submitted = jobs.Submit(std::make_unique<ReadIndexJob>(*cache, m_shelf)); !submitted) {
        m_shelf->Refuse("could not start reading " + std::string(nexum::assets::kCacheIndexName) + ": " +
                        submitted.error().message);
    }
}

ModelList::~ModelList() = default;

ModelListState ModelList::State() const noexcept {
    return m_shelf->state;
}

std::span<const std::string> ModelList::Names() const noexcept {
    return m_shelf->names;
}

const std::string& ModelList::Refusal() const noexcept {
    return m_shelf->refusal;
}

} // namespace mu::viewer
