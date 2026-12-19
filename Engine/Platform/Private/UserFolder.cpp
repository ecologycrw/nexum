#include "Nexum/Platform/UserFolder.hpp"

#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

#include <SDL3/SDL.h>

#include "SdlFile.hpp"

namespace nexum::platform {

namespace {

struct FreeSdlText {
    void operator()(char* text) const noexcept { SDL_free(text); }
};

// A text given by SDL, which goes back to SDL when the pointer goes away.
using SdlText = std::unique_ptr<char, FreeSdlText>;

[[nodiscard]] constexpr bool IsAsciiLetterOrDigit(char letter) noexcept {
    return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z') ||
           (letter >= '0' && letter <= '9');
}

// The rule of UserFolder.hpp: ASCII letters, digits and spaces, not empty and without a space at either end.
[[nodiscard]] constexpr bool IsFolderName(std::string_view name) noexcept {
    if (name.empty() || name.front() == ' ' || name.back() == ' ') {
        return false;
    }
    for (const char letter : name) {
        if (letter != ' ' && !IsAsciiLetterOrDigit(letter)) {
            return false;
        }
    }
    return true;
}

[[nodiscard]] std::string NameRule(std::string_view which) {
    return "the name of the " + std::string(which) +
           " must be ASCII letters, digits and spaces, not empty and without a space at either end";
}

} // namespace

core::Result<std::filesystem::path> UserFolder(std::string_view organization, std::string_view program) {
    if (!IsFolderName(organization)) {
        return core::MakeError(NameRule("organization"));
    }
    if (!IsFolderName(program)) {
        return core::MakeError(NameRule("program"));
    }
    const std::string organizationText(organization);
    const std::string programText(program);
    const SdlText folder(SDL_GetPrefPath(organizationText.c_str(), programText.c_str()));
    if (!folder) {
        return core::MakeError(std::string("the system could not give the user folder: ") + SDL_GetError());
    }
    // SDL ends the path with a separator; without it, the last part of the path is the folder of the program.
    std::filesystem::path path = PathFromUtf8(folder.get());
    if (!path.has_filename()) {
        path = path.parent_path();
    }
    return path;
}

} // namespace nexum::platform
