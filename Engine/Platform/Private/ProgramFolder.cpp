#include "Nexum/Platform/ProgramFolder.hpp"

#include <filesystem>
#include <string>

#include <SDL3/SDL.h>

#include "SdlFile.hpp"

namespace nexum::platform {

core::Result<std::filesystem::path> ProgramFolder() {
    // SDL asks the system for the program file itself, on each system in its own way, and keeps the text: it
    // is never given back.
    const char* const folder = SDL_GetBasePath();
    if (folder == nullptr) {
        return core::MakeError(std::string("the system could not give the folder of the program: ") +
                               SDL_GetError());
    }
    // SDL ends the path with a separator; without it, the last part of the path is the folder itself.
    std::filesystem::path path = PathFromUtf8(folder);
    if (!path.has_filename()) {
        path = path.parent_path();
    }
    return path;
}

} // namespace nexum::platform
