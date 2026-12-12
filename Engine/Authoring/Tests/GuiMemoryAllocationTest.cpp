// CA-14 of slice 5: the memory of ImGui is asked through the global new of C++, so the allocation counter,
// which the test of the frame uses (INV-13), also sees the requests of ImGui. Without the memory functions of
// the shell, ImGui would ask malloc, which the counter does not see.
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>

#include "AllocationCounter.hpp"
#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"

using frame_allocations::AllocationCounter;
using frame_allocations::AllocationTally;
using nexum::authoring::ToolShell;
using nexum::debug::Logger;
using nexum::test_support::MemoryLogSink;

namespace {

constexpr std::size_t kBlockBytes = 1000;

} // namespace

TEST_CASE("[0005-CA-14] the allocation counter sees each block of memory that ImGui asks for") {
    MemoryLogSink sink;
    Logger log(sink);
    const ToolShell shell(log);

    AllocationTally tally;
    void* block = nullptr;
    {
        const AllocationCounter counter;
        block = ImGui::MemAlloc(kBlockBytes);
        tally = counter.Tally();
    }
    ImGui::MemFree(block);

    CHECK(block != nullptr);
    CHECK(tally.requests == 1);
    CHECK(tally.bytes >= kBlockBytes);
}

TEST_CASE("[0005-CA-14] the allocation counter sees the memory of the context of ImGui") {
    MemoryLogSink sink;
    Logger log(sink);

    AllocationTally tally;
    {
        const AllocationCounter counter;
        const ToolShell shell(log);
        tally = counter.Tally();
    }

    // The context keeps the input and the style of ImGui inside it, so it alone is larger than both. Without
    // it, the counter would see only the state of the shell and the line of the log, a few hundred bytes.
    const std::uint64_t contextAtLeast = sizeof(ImGuiIO) + sizeof(ImGuiStyle);
    INFO("the counter saw ", tally.bytes, " bytes; the context needs at least ", contextAtLeast);
    CHECK(tally.bytes >= contextAtLeast);
}
