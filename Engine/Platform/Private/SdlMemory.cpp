#include "Nexum/Platform/SdlMemory.hpp"

#include <SDL3/SDL.h>

#include <memory>

namespace nexum::platform {

namespace {

struct FreeSdlMemory {
    void operator()(void* memory) const noexcept { SDL_free(memory); }
};

// Memory given by SDL, which goes back to SDL when the pointer goes away.
using SdlBlock = std::unique_ptr<void, FreeSdlMemory>;

} // namespace

// The functions of the engine have the default calling convention of C++, which is the one SDL declares
// (SDLCALL), so SDL takes them as they are. SDL refuses a missing function and keeps the ones it had.
bool ReplaceSdlMemoryFunctions(const SdlMemoryFunctions& functions) noexcept {
    return SDL_SetMemoryFunctions(functions.allocate, functions.allocateZeroed, functions.resize,
                                  functions.release);
}

// SDL_realloc of no memory asks for new memory, through the resize function.
void ExerciseSdlMemory(std::size_t bytes) noexcept {
    const SdlBlock asked(SDL_malloc(bytes));
    const SdlBlock resized(SDL_realloc(nullptr, 2 * bytes));
    const SdlBlock zeroed(SDL_calloc(1, bytes));
}

} // namespace nexum::platform
