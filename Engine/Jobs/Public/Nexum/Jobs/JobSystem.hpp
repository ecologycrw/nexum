#pragma once

// The workers of the engine (docs/ARCHITECTURE.md, "Threads e filas"; IV.3 of the reference spec). A job runs
// on a worker, away from the main thread, and its result reaches the main thread through the queue of
// completions, which the main thread reads at every frame without waiting (INV-06). The workers never talk to
// the GPU and never touch the world: what a job makes stays inside it until the main thread completes it.
//
// Today every job has the same priority and the jobs start in the order they were submitted (TD-0048). The
// priorities of IV.3 arrive as a parameter of Submit, without changing who submits.

#include <cstddef>
#include <memory>

#include "Nexum/Core/Result.hpp"

namespace nexum::jobs {

// The work of one job, in two parts. Run reads, decodes and builds data on the CPU, on a worker; Complete
// hands the result over, on the main thread. A job keeps its errors inside itself, by value, and never throws
// (INV-14).
class Job {
public:
    Job() = default;
    Job(const Job&) = delete;
    Job& operator=(const Job&) = delete;
    Job(Job&&) = delete;
    Job& operator=(Job&&) = delete;
    virtual ~Job() = default;

    // Runs once, on a worker. Never the GPU and never the world.
    virtual void Run() = 0;
    // Runs once, after Run, on the thread that calls JobSystem::Poll. It must not call Poll.
    virtual void Complete() = 0;
};

// How many workers a computer with `cores` logical cores gets: one less than the cores, so the main thread
// keeps one, and at least 1 and at most 8 (IV.3). A computer that does not say how many cores it has counts
// as one.
[[nodiscard]] std::size_t WorkersFor(std::size_t cores) noexcept;

struct JobSystemOptions {
    // The logical cores the workers are counted from (WorkersFor); 0 asks the computer.
    std::size_t cores = 0;
    // How many jobs the system holds at once, from Submit until Poll completes them. The room is reserved
    // when the system starts, so Submit, the workers and Poll never ask for memory afterwards.
    std::size_t capacity = 64;
};

class JobSystem {
public:
    // Starts the workers. An error means a worker could not be started, or the options give no room for a
    // job.
    [[nodiscard]] static core::Result<std::unique_ptr<JobSystem>> Start(const JobSystemOptions& options);

    JobSystem(const JobSystem&) = delete;
    JobSystem& operator=(const JobSystem&) = delete;
    JobSystem(JobSystem&&) = delete;
    JobSystem& operator=(JobSystem&&) = delete;
    // Stops the system, as Stop does.
    ~JobSystem();

    // Puts the job at the end of the queue; a free worker runs it. An error means the system is stopping, or
    // it is full; the job is then destroyed here, and neither of its parts runs.
    [[nodiscard]] core::Result<void> Submit(std::unique_ptr<Job> job);

    // Completes every job that ended since the last call, in the order they ended, on the calling thread, and
    // then destroys them; gives how many. It never waits for a worker. Only one thread polls: the main one.
    std::size_t Poll();

    // From now on, no job starts and Submit refuses. The jobs already running go on to their end. It does not
    // wait.
    void RequestStop() noexcept;

    // Asks to stop, waits for the running jobs to end and for every worker to finish, and destroys the jobs
    // that never started, without running either of their parts. No job that started is lost or runs twice:
    // Poll still completes the ones that ended.
    void Stop() noexcept;

    [[nodiscard]] std::size_t WorkerCount() const noexcept;

    // What the workers share with the main thread; only JobSystem.cpp knows it. Use Start, not this.
    struct State;
    explicit JobSystem(std::unique_ptr<State> state) noexcept;

private:
    std::unique_ptr<State> m_state;
};

} // namespace nexum::jobs
