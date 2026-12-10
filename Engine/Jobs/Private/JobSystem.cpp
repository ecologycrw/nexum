#include "Nexum/Jobs/JobSystem.hpp"

#include <algorithm>
#include <condition_variable>
#include <cstddef>
#include <mutex>
#include <string>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

#include "Nexum/Core/Assert.hpp"

namespace nexum::jobs {

namespace {

constexpr std::size_t kMostWorkers = 8;

} // namespace

std::size_t WorkersFor(std::size_t cores) noexcept {
    return std::clamp<std::size_t>(cores > 0 ? cores - 1 : 0, 1, kMostWorkers);
}

struct JobSystem::State {
    explicit State(std::size_t givenCapacity) : capacity(givenCapacity), waiting(givenCapacity) {
        endedBack.reserve(capacity);
        endedFront.reserve(capacity);
    }

    std::size_t capacity;

    // The queue of jobs, a ring of `capacity` places: the workers take from the head, and Submit writes after
    // the last. `held` counts every job from Submit until Poll completes it, so neither queue ever holds more
    // than `capacity` jobs.
    std::mutex queueMutex;
    std::condition_variable jobWaiting;
    std::vector<std::unique_ptr<Job>> waiting;
    std::size_t head = 0;
    std::size_t waitingCount = 0;
    std::size_t held = 0;
    bool stopping = false;

    // The queue of completions: the workers add the jobs that ended to the back; Poll swaps the two.
    std::mutex endedMutex;
    std::vector<std::unique_ptr<Job>> endedBack;
    std::vector<std::unique_ptr<Job>> endedFront;
    bool polling = false;

    std::vector<std::thread> workers;
};

namespace {

using State = JobSystem::State;

// Takes the next job of the queue, waiting while it is empty. Gives nothing once the system is stopping, even
// with jobs still in the queue: those are destroyed by Stop, never started.
[[nodiscard]] std::unique_ptr<Job> TakeJob(State& state) {
    std::unique_lock lock(state.queueMutex);
    state.jobWaiting.wait(lock, [&state] { return state.stopping || state.waitingCount > 0; });
    if (state.stopping) {
        return nullptr;
    }
    std::unique_ptr<Job> job = std::move(state.waiting[state.head]);
    state.head = (state.head + 1) % state.capacity;
    --state.waitingCount;
    return job;
}

void Work(State& state) {
    while (std::unique_ptr<Job> job = TakeJob(state)) {
        job->Run();
        const std::lock_guard lock(state.endedMutex);
        state.endedBack.push_back(std::move(job));
    }
}

void AskToStop(State& state) noexcept {
    {
        const std::lock_guard lock(state.queueMutex);
        state.stopping = true;
    }
    state.jobWaiting.notify_all();
}

// Waits for every worker that started, and destroys the jobs that never started. Destroying them belongs to
// the calling thread, as completing does.
void EndWorkers(State& state) noexcept {
    AskToStop(state);
    for (std::thread& worker : state.workers) {
        if (worker.joinable()) {
            worker.join();
        }
    }
    const std::lock_guard lock(state.queueMutex);
    for (; state.waitingCount > 0; --state.waitingCount) {
        state.waiting[state.head].reset();
        state.head = (state.head + 1) % state.capacity;
        --state.held;
    }
}

} // namespace

core::Result<std::unique_ptr<JobSystem>> JobSystem::Start(const JobSystemOptions& options) {
    if (options.capacity == 0) {
        return core::MakeError("the job system needs room for at least one job");
    }
    const std::size_t cores = options.cores > 0 ? options.cores : std::thread::hardware_concurrency();
    const std::size_t workers = WorkersFor(cores);

    auto state = std::make_unique<State>(options.capacity);
    State& running = *state;
    running.workers.reserve(workers);
    // A worker that cannot start comes from the system, as an exception of the standard library; the ones
    // that started are ended before the error goes back.
    try {
        for (std::size_t index = 0; index < workers; ++index) {
            running.workers.emplace_back([&running] { Work(running); });
        }
    } catch (const std::system_error& error) {
        EndWorkers(running);
        return core::MakeError(std::string("could not start a worker: ") + error.what());
    }
    return std::make_unique<JobSystem>(std::move(state));
}

JobSystem::JobSystem(std::unique_ptr<State> state) noexcept : m_state(std::move(state)) {}

JobSystem::~JobSystem() {
    // The jobs that ended and were never completed are destroyed with the queue of completions.
    Stop();
}

core::Result<void> JobSystem::Submit(std::unique_ptr<Job> job) {
    if (job == nullptr) {
        return core::MakeError("the job system got no job");
    }
    State& state = *m_state;
    {
        const std::lock_guard lock(state.queueMutex);
        if (state.stopping) {
            return core::MakeError("the job system is stopping and starts no new job");
        }
        if (state.held == state.capacity) {
            return core::MakeError("the job system is full: " + std::to_string(state.capacity) +
                                   " jobs are waiting, running or not completed yet");
        }
        state.waiting[(state.head + state.waitingCount) % state.capacity] = std::move(job);
        ++state.waitingCount;
        ++state.held;
    }
    state.jobWaiting.notify_one();
    return {};
}

std::size_t JobSystem::Poll() {
    State& state = *m_state;
    NEXUM_ASSERT(!state.polling);
    state.polling = true;
    {
        const std::lock_guard lock(state.endedMutex);
        state.endedFront.swap(state.endedBack);
    }
    for (const std::unique_ptr<Job>& job : state.endedFront) {
        job->Complete();
    }
    const std::size_t completed = state.endedFront.size();
    state.endedFront.clear();
    if (completed > 0) {
        const std::lock_guard lock(state.queueMutex);
        state.held -= completed;
    }
    state.polling = false;
    return completed;
}

void JobSystem::RequestStop() noexcept {
    AskToStop(*m_state);
}

void JobSystem::Stop() noexcept {
    EndWorkers(*m_state);
}

std::size_t JobSystem::WorkerCount() const noexcept {
    return m_state->workers.size();
}

} // namespace nexum::jobs
