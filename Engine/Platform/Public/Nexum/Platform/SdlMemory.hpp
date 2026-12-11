#pragma once

#include <cstddef>

// Only for the test programs that count the requests for memory (P-0004 and
// tests/architecture/frame_allocations): the engine itself never changes where SDL takes its memory from.

namespace nexum::platform {

// The four functions through which SDL asks for memory and gives it back, with the meaning of malloc, calloc,
// realloc and free of the C library. SDL calls them from any of its threads.
struct SdlMemoryFunctions {
    void* (*allocate)(std::size_t size) noexcept = nullptr;
    void* (*allocateZeroed)(std::size_t count, std::size_t size) noexcept = nullptr;
    void* (*resize)(void* memory, std::size_t size) noexcept = nullptr;
    void (*release)(void* memory) noexcept = nullptr;
};

// From now on, SDL asks for its memory through `functions`. It must run before SDL asks for any memory, which
// means before main, because memory given by one set of functions cannot go back through another. False, and
// nothing changes, when one of the functions is missing.
[[nodiscard]] bool ReplaceSdlMemoryFunctions(const SdlMemoryFunctions& functions) noexcept;

// SDL asks for `bytes` bytes through the allocate function, for twice as many through the resize function and
// for `bytes` zeroed bytes through the allocateZeroed function, and gives all of it back: three requests, of
// four times `bytes` in all, in this order. It lets a test see where SDL takes its memory from (CA-04 of
// specs/0004-visualizador/spec.md).
void ExerciseSdlMemory(std::size_t bytes) noexcept;

} // namespace nexum::platform
