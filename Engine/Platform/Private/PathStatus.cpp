#include "Nexum/Platform/PathStatus.hpp"

#include <filesystem>
#include <string>

#include <SDL3/SDL.h>

#include "SdlFile.hpp"

namespace nexum::platform {

core::Result<PathStatus> ReadPathStatus(const std::filesystem::path& path) {
    const std::string text = ToUtf8(path);
    SDL_PathInfo info{};
    if (!SDL_GetPathInfo(text.c_str(), &info)) {
        return core::MakeError(std::string("the system could not give its status: ") + SDL_GetError());
    }
    PathStatus status;
    status.lastChange = info.modify_time;
    switch (info.type) {
    case SDL_PATHTYPE_FILE:
        status.kind = PathKind::File;
        status.size = info.size;
        break;
    case SDL_PATHTYPE_DIRECTORY:
        status.kind = PathKind::Folder;
        break;
    case SDL_PATHTYPE_OTHER:
        status.kind = PathKind::Other;
        break;
    case SDL_PATHTYPE_NONE:
        // SDL answers false for a path that does not exist; this keeps the answer right if it ever changes.
        return core::MakeError("the system could not give its status: it does not exist");
    }
    return status;
}

} // namespace nexum::platform
