#include "Nexum/Platform/EnvironmentPath.hpp"

#include <filesystem>
#include <optional>

#include <SDL3/SDL.h>

#include "SdlFile.hpp"

namespace nexum::platform {

std::optional<std::filesystem::path> EnvironmentPath(const char* name) {
    // SDL keeps a copy of the environment of the program, in UTF-8 on every system, which any thread may
    // read. The text is SDL's: it is copied at once.
    const char* const value = SDL_getenv(name);
    if (value == nullptr || *value == '\0') {
        return std::nullopt;
    }
    return PathFromUtf8(value);
}

} // namespace nexum::platform
