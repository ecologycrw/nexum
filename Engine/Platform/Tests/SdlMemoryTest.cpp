#include <doctest/doctest.h>

#include <cstddef>
#include <string>

#include "AllocationCounter.hpp"
#include "Nexum/Platform/SdlMemory.hpp"

using frame_allocations::AllocationCounter;
using frame_allocations::AllocationTally;
using nexum::platform::ExerciseSdlMemory;
using nexum::platform::ReplaceSdlMemoryFunctions;
using nexum::platform::SdlMemoryFunctions;

namespace {

constexpr std::size_t kBytes = 1000;

void* NoMemory(std::size_t /*size*/) noexcept {
    return nullptr;
}

} // namespace

// The counter gives SDL its memory functions before main, so what SDL asks for on the counted thread is
// counted like the requests made through new. Without them, SDL would ask the C library, and the tally would
// be zero.
TEST_CASE("[0004-CA-04] the counter sees the memory that SDL asks for on its thread") {
    REQUIRE(frame_allocations::CountsSdlRequests());

    AllocationTally tally;
    {
        const AllocationCounter counter;
        ExerciseSdlMemory(kBytes);
        tally = counter.Tally();
    }
    const std::string origins = frame_allocations::DescribeCountedRequests();
    CHECK_MESSAGE(tally.requests == 3, origins);
    CHECK(tally.bytes == 4 * kBytes);
    if constexpr (frame_allocations::kRecordsCallStacks) {
        CHECK(origins.starts_with("request 1 (1000 bytes):\n  "));
        CHECK(origins.find("request 2 (2000 bytes):\n  ") != std::string::npos);
        CHECK(origins.find("request 3 (1000 bytes):\n  ") != std::string::npos);
    }

    // Outside a counter, nothing SDL asks for is counted.
    ExerciseSdlMemory(kBytes);
    AllocationTally fresh;
    {
        const AllocationCounter counter;
        fresh = counter.Tally();
    }
    CHECK(fresh.requests == 0);
}

// A set with a missing function is refused, and SDL keeps the functions of the counter.
TEST_CASE("[0004-CA-04] a set of memory functions with one missing is refused") {
    SdlMemoryFunctions incomplete;
    incomplete.allocate = NoMemory;
    CHECK_FALSE(ReplaceSdlMemoryFunctions(incomplete));

    AllocationTally tally;
    {
        const AllocationCounter counter;
        ExerciseSdlMemory(kBytes);
        tally = counter.Tally();
    }
    CHECK(tally.requests == 3);
    CHECK(tally.bytes == 4 * kBytes);
}
