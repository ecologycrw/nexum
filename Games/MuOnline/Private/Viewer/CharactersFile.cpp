#include "Mu/Viewer/CharactersFile.hpp"

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

#include "Nexum/Core/Json.hpp"

namespace mu::viewer {

nexum::core::Result<characters::CharactersData> ReadCharactersFile(const nexum::assets::Vfs& vfs) {
    const std::string name(kCharactersFileName);
    // The limit of the JSON reader, so the VFS refuses a larger file before it reads the content.
    const nexum::core::Result<std::vector<std::byte>> bytes = vfs.Read(name, nexum::core::kJsonMaxBytes);
    if (!bytes) {
        return nexum::core::MakeError("could not read " + name + ": " + bytes.error().message);
    }
    std::string text(bytes->size(), '\0');
    std::ranges::transform(*bytes, text.begin(), [](std::byte unit) { return static_cast<char>(unit); });
    auto data = characters::ReadCharactersData(text);
    if (!data) {
        return nexum::core::MakeError("the file " + name + " is not valid: " + data.error().message);
    }
    return data;
}

} // namespace mu::viewer
