#include "ToolFiles.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>

#include "Mu/Viewer/CharactersFile.hpp"
#include "Nexum/AssetLoading/FolderSource.hpp"
#include "Nexum/Core/Assert.hpp"
#include "Nexum/Platform/ProgramFolder.hpp"

namespace mu::app {

namespace core = nexum::core;
namespace platform = nexum::platform;

namespace {

// The tools mount the cache over the folder data next to the program, as the VFS puts the converted content
// over the game's own (Nexum/Assets/Vfs.hpp): a file of the cache with the name of a data file takes its
// place.
constexpr std::int32_t kCachePriority = 1;
constexpr std::int32_t kDataPriority = 0;

// The folder next to MuClient where the build copies Games/MuOnline/Data (App/CMakeLists.txt).
constexpr std::string_view kDataFolder = "data";

// What ReadDataOfCharacters reads, without the log.
[[nodiscard]] core::Result<characters::CharactersData> ReadProgramData(nexum::assets::Vfs& vfs) {
    auto program = platform::ProgramFolder();
    if (!program) {
        return tl::unexpected(program.error());
    }
    auto source = nexum::asset_loading::FolderSource::Open(*program / kDataFolder);
    if (!source) {
        return core::MakeError("could not open the folder data next to the program: " +
                               source.error().message);
    }
    if (auto mounted = vfs.Mount(std::move(*source), kDataPriority); !mounted) {
        return core::MakeError("could not mount the folder data next to the program: " +
                               mounted.error().message);
    }
    return viewer::ReadCharactersFile(vfs);
}

// What the log says of the data of the characters read.
[[nodiscard]] std::string CountsOf(const characters::CharactersData& data) {
    return std::to_string(data.playerActions.size()) + " actions of the player, " +
           std::to_string(data.classes.size()) + " classes, " + std::to_string(data.monsterModels.size()) +
           " monster models and " + std::to_string(data.monsters.size()) + " monsters";
}

} // namespace

core::Result<std::unique_ptr<nexum::assets::Vfs>>
OpenToolCache(const ClientOptions& options, const ToolName& tool, nexum::debug::Logger& log) {
    NEXUM_ASSERT(options.cachePath.has_value());
    const std::string& folder = *options.cachePath;
    auto source = nexum::asset_loading::FolderSource::Open(std::filesystem::path(folder));
    if (!source) {
        return core::MakeError("could not open the cache " + folder + ": " + source.error().message);
    }
    for (const std::string& skipped : (*source)->NotFollowed()) {
        std::string warning(tool.name);
        warning += " does not follow ";
        warning += skipped;
        warning += " in the cache ";
        warning += folder;
        warning += ": it is a link, or neither a file nor a folder";
        log.Warning(tool.category, warning);
    }
    auto cache = std::make_unique<nexum::assets::Vfs>();
    if (auto mounted = cache->Mount(std::move(*source), kCachePriority); !mounted) {
        return core::MakeError("could not mount the cache " + folder + ": " + mounted.error().message);
    }
    return cache;
}

core::Result<characters::CharactersData> ReadDataOfCharacters(nexum::assets::Vfs& vfs, const ToolName& tool,
                                                              nexum::debug::Logger& log) {
    core::Result<characters::CharactersData> data = ReadProgramData(vfs);
    if (data) {
        log.Info(tool.category, "read the data of the characters from " +
                                    std::string(viewer::kCharactersFileName) + ": " + CountsOf(*data));
    } else {
        log.Warning(tool.category,
                    std::string(tool.name) +
                        " has no data of the characters and of the monsters: " + data.error().message);
    }
    return data;
}

} // namespace mu::app
