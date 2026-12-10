// The workers, the queue of jobs and the queue of completions (specs/0004-visualizador/spec.md, CA-07). The
// jobs of these tests write what happened to them in a record; a gate holds the jobs that must stay running.
#include <array>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "Nexum/Jobs/JobSystem.hpp"

namespace {

using nexum::jobs::Job;
using nexum::jobs::JobSystem;
using nexum::jobs::JobSystemOptions;
using nexum::jobs::WorkersFor;

// The longest a test waits for the workers. A gate that is never opened lets its jobs go after it, so a
// failing test ends instead of hanging.
constexpr auto kWait = std::chrono::seconds(10);

class Gate {
public:
    void Open() {
        {
            const std::lock_guard lock(m_mutex);
            m_open = true;
        }
        m_changed.notify_all();
    }

    void Wait() {
        std::unique_lock lock(m_mutex);
        static_cast<void>(m_changed.wait_for(lock, kWait, [this] { return m_open; }));
    }

private:
    std::mutex m_mutex;
    std::condition_variable m_changed;
    bool m_open = false;
};

// What happened to each job of a test, by its number.
class Record {
public:
    explicit Record(std::size_t jobs)
        : m_runs(jobs, 0), m_ends(jobs, 0), m_completions(jobs, 0), m_destructions(jobs, 0),
          m_runThreads(jobs), m_completeThreads(jobs) {}

    void Started(std::size_t id) {
        {
            const std::lock_guard lock(m_mutex);
            ++m_runs[id];
            m_runThreads[id] = std::this_thread::get_id();
            ++m_started;
        }
        m_changed.notify_all();
    }

    void Ended(std::size_t id) {
        {
            const std::lock_guard lock(m_mutex);
            ++m_ends[id];
            ++m_ended;
        }
        m_changed.notify_all();
    }

    void Completed(std::size_t id) {
        const std::lock_guard lock(m_mutex);
        ++m_completions[id];
        m_completeThreads[id] = std::this_thread::get_id();
        m_completionOrder.push_back(id);
    }

    void Destroyed(std::size_t id) {
        const std::lock_guard lock(m_mutex);
        ++m_destructions[id];
    }

    // Waits until `count` jobs have started, or ended; false when the time is over first.
    [[nodiscard]] bool WaitForStarted(std::size_t count) {
        std::unique_lock lock(m_mutex);
        return m_changed.wait_for(lock, kWait, [&] { return m_started >= count; });
    }
    [[nodiscard]] bool WaitForEnded(std::size_t count) {
        std::unique_lock lock(m_mutex);
        return m_changed.wait_for(lock, kWait, [&] { return m_ended >= count; });
    }

    [[nodiscard]] std::size_t Started() {
        const std::lock_guard lock(m_mutex);
        return m_started;
    }
    [[nodiscard]] int Runs(std::size_t id) {
        const std::lock_guard lock(m_mutex);
        return m_runs[id];
    }
    [[nodiscard]] int Ends(std::size_t id) {
        const std::lock_guard lock(m_mutex);
        return m_ends[id];
    }
    [[nodiscard]] int Completions(std::size_t id) {
        const std::lock_guard lock(m_mutex);
        return m_completions[id];
    }
    [[nodiscard]] int Destructions(std::size_t id) {
        const std::lock_guard lock(m_mutex);
        return m_destructions[id];
    }
    [[nodiscard]] std::thread::id RunThread(std::size_t id) {
        const std::lock_guard lock(m_mutex);
        return m_runThreads[id];
    }
    [[nodiscard]] std::thread::id CompleteThread(std::size_t id) {
        const std::lock_guard lock(m_mutex);
        return m_completeThreads[id];
    }
    [[nodiscard]] std::vector<std::size_t> CompletionOrder() {
        const std::lock_guard lock(m_mutex);
        return m_completionOrder;
    }

private:
    std::mutex m_mutex;
    std::condition_variable m_changed;
    std::vector<int> m_runs;
    std::vector<int> m_ends;
    std::vector<int> m_completions;
    std::vector<int> m_destructions;
    std::vector<std::thread::id> m_runThreads;
    std::vector<std::thread::id> m_completeThreads;
    std::vector<std::size_t> m_completionOrder;
    std::size_t m_started = 0;
    std::size_t m_ended = 0;
};

class TestJob final : public Job {
public:
    TestJob(Record& record, std::size_t id, Gate* gate) : m_record(record), m_id(id), m_gate(gate) {}
    TestJob(const TestJob&) = delete;
    TestJob& operator=(const TestJob&) = delete;
    TestJob(TestJob&&) = delete;
    TestJob& operator=(TestJob&&) = delete;
    ~TestJob() override { m_record.Destroyed(m_id); }

    void Run() override {
        m_record.Started(m_id);
        if (m_gate != nullptr) {
            m_gate->Wait();
        }
        m_record.Ended(m_id);
    }

    void Complete() override { m_record.Completed(m_id); }

private:
    Record& m_record;
    std::size_t m_id;
    Gate* m_gate;
};

[[nodiscard]] std::unique_ptr<JobSystem> StartFor(std::size_t cores, std::size_t capacity = 64) {
    JobSystemOptions options;
    options.cores = cores;
    options.capacity = capacity;
    auto system = JobSystem::Start(options);
    REQUIRE(system.has_value());
    return std::move(*system);
}

void SubmitJobs(JobSystem& system, Record& record, std::size_t first, std::size_t count,
                Gate* gate = nullptr) {
    for (std::size_t id = first; id < first + count; ++id) {
        const auto submitted = system.Submit(std::make_unique<TestJob>(record, id, gate));
        REQUIRE(submitted.has_value());
    }
}

// Polls, as the main thread does at every frame, until `total` jobs are completed or the time is over.
[[nodiscard]] std::size_t PollUntil(JobSystem& system, std::size_t total) {
    std::size_t completed = 0;
    for (int attempt = 0; attempt < 10'000 && completed < total; ++attempt) {
        completed += system.Poll();
        if (completed < total) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
    return completed;
}

[[nodiscard]] std::string RefusalOf(JobSystem& system, std::unique_ptr<Job> job) {
    const auto submitted = system.Submit(std::move(job));
    REQUIRE_FALSE(submitted.has_value());
    return submitted.error().message;
}

} // namespace

TEST_CASE("[0004-CA-07] a computer gets one worker less than its cores, at least 1 and at most 8") {
    CHECK(WorkersFor(0) == 1);
    CHECK(WorkersFor(1) == 1);
    CHECK(WorkersFor(2) == 1);
    CHECK(WorkersFor(3) == 2);
    CHECK(WorkersFor(4) == 3);
    CHECK(WorkersFor(8) == 7);
    CHECK(WorkersFor(9) == 8);
    CHECK(WorkersFor(16) == 8);
    CHECK(WorkersFor(128) == 8);
}

TEST_CASE("[0004-CA-07] the system starts the workers of its cores, and that many jobs run at once") {
    constexpr std::array<std::pair<std::size_t, std::size_t>, 3> kCoresAndWorkers{{{1, 1}, {3, 2}, {64, 8}}};
    for (const auto& [cores, workers] : kCoresAndWorkers) {
        CAPTURE(cores);
        Record record(workers + 1);
        Gate gate;
        auto system = StartFor(cores);
        CHECK(system->WorkerCount() == workers);

        // One job more than the workers: all of them start but that one, which waits for a free worker.
        SubmitJobs(*system, record, 0, workers + 1, &gate);
        REQUIRE(record.WaitForStarted(workers));
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        CHECK(record.Started() == workers);

        gate.Open();
        CHECK(PollUntil(*system, workers + 1) == workers + 1);
    }
}

TEST_CASE("[0004-CA-07] without the cores given, the system counts the cores of the computer") {
    auto system = StartFor(0);
    CHECK(system->WorkerCount() == WorkersFor(std::thread::hardware_concurrency()));
}

TEST_CASE(
    "[0004-CA-07] the jobs run on the workers, and each result reaches the main thread only through Poll") {
    constexpr std::size_t kJobs = 20;
    Record record(kJobs);
    auto system = StartFor(3);
    const std::thread::id mainThread = std::this_thread::get_id();

    SubmitJobs(*system, record, 0, kJobs);
    REQUIRE(record.WaitForEnded(kJobs));
    // Every job ended on a worker, and none is completed before the main thread polls.
    for (std::size_t id = 0; id < kJobs; ++id) {
        CAPTURE(id);
        CHECK(record.Runs(id) == 1);
        CHECK(record.RunThread(id) != mainThread);
        CHECK(record.Completions(id) == 0);
        CHECK(record.Destructions(id) == 0);
    }

    CHECK(PollUntil(*system, kJobs) == kJobs);
    for (std::size_t id = 0; id < kJobs; ++id) {
        CAPTURE(id);
        CHECK(record.Completions(id) == 1);
        CHECK(record.CompleteThread(id) == mainThread);
        CHECK(record.Destructions(id) == 1);
    }
    CHECK(system->Poll() == 0);
}

TEST_CASE("[0004-CA-07] Poll completes nothing and does not wait while the jobs run") {
    Record record(1);
    Gate gate;
    auto system = StartFor(3);
    SubmitJobs(*system, record, 0, 1, &gate);
    REQUIRE(record.WaitForStarted(1));

    CHECK(system->Poll() == 0);
    CHECK(record.Completions(0) == 0);

    gate.Open();
    CHECK(PollUntil(*system, 1) == 1);
    CHECK(record.Completions(0) == 1);
}

TEST_CASE("[0004-CA-07] with one worker, the results arrive in the order the jobs were submitted") {
    constexpr std::size_t kJobs = 10;
    Record record(kJobs);
    auto system = StartFor(1);
    SubmitJobs(*system, record, 0, kJobs);

    CHECK(PollUntil(*system, kJobs) == kJobs);
    CHECK(record.CompletionOrder() == std::vector<std::size_t>{0, 1, 2, 3, 4, 5, 6, 7, 8, 9});
}

TEST_CASE(
    "[0004-CA-07] stopping with jobs in the queue ends every worker, and no job that started is lost or runs "
    "twice") {
    constexpr std::size_t kJobs = 6;
    Record record(kJobs + 1);
    Gate gate;
    auto system = StartFor(3);
    const std::thread::id mainThread = std::this_thread::get_id();

    // Two jobs running on the two workers, held by the gate, and four in the queue.
    SubmitJobs(*system, record, 0, kJobs, &gate);
    REQUIRE(record.WaitForStarted(2));

    system->RequestStop();
    CHECK(RefusalOf(*system, std::make_unique<TestJob>(record, kJobs, nullptr)) ==
          "the job system is stopping and starts no new job");
    CHECK(record.Destructions(kJobs) == 1);

    // The running jobs go on to their end, and the workers take nothing more from the queue.
    gate.Open();
    system->Stop();
    for (std::size_t id = 0; id < 2; ++id) {
        CAPTURE(id);
        CHECK(record.Runs(id) == 1);
        CHECK(record.Ends(id) == 1);
        CHECK(record.Destructions(id) == 0);
    }
    for (std::size_t id = 2; id <= kJobs; ++id) {
        CAPTURE(id);
        CHECK(record.Runs(id) == 0);
        CHECK(record.Completions(id) == 0);
        CHECK(record.Destructions(id) == 1);
    }

    // The two that ended are still completed, once each, on the main thread.
    CHECK(system->Poll() == 2);
    for (std::size_t id = 0; id < 2; ++id) {
        CAPTURE(id);
        CHECK(record.Completions(id) == 1);
        CHECK(record.CompleteThread(id) == mainThread);
        CHECK(record.Destructions(id) == 1);
    }
    CHECK(system->Poll() == 0);

    // A second stop finds nothing to do.
    system->Stop();
    CHECK(system->Poll() == 0);
}

TEST_CASE("[0004-CA-07] destroying the system with jobs in the queue runs no job twice and destroys every "
          "job once") {
    constexpr std::size_t kJobs = 50;
    Record record(kJobs);
    {
        auto system = StartFor(2);
        SubmitJobs(*system, record, 0, kJobs);
    }
    for (std::size_t id = 0; id < kJobs; ++id) {
        CAPTURE(id);
        CHECK(record.Runs(id) <= 1);
        CHECK(record.Ends(id) == record.Runs(id));
        CHECK(record.Completions(id) == 0);
        CHECK(record.Destructions(id) == 1);
    }
}

TEST_CASE("[0004-CA-07] a full system refuses a job until Poll completes one") {
    Record record(4);
    Gate gate;
    auto system = StartFor(3, 2);
    SubmitJobs(*system, record, 0, 2, &gate);

    CHECK(RefusalOf(*system, std::make_unique<TestJob>(record, 2, nullptr)) ==
          "the job system is full: 2 jobs are waiting, running or not completed yet");
    CHECK(record.Runs(2) == 0);
    CHECK(record.Destructions(2) == 1);

    // A job that ended still holds its room until Poll completes it.
    gate.Open();
    REQUIRE(record.WaitForEnded(2));
    CHECK(RefusalOf(*system, std::make_unique<TestJob>(record, 2, nullptr)) ==
          "the job system is full: 2 jobs are waiting, running or not completed yet");

    CHECK(PollUntil(*system, 2) == 2);
    SubmitJobs(*system, record, 3, 1);
    CHECK(PollUntil(*system, 1) == 1);
    CHECK(record.Completions(3) == 1);
}

TEST_CASE("the system refuses an empty job and options with no room for a job") {
    auto system = StartFor(3);
    CHECK(RefusalOf(*system, nullptr) == "the job system got no job");

    JobSystemOptions options;
    options.capacity = 0;
    const auto refused = JobSystem::Start(options);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().message == "the job system needs room for at least one job");
}
