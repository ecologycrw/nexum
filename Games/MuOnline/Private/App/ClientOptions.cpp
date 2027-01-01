#include "Mu/App/ClientOptions.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/Protocol/Dialect.hpp"
#include "Mu/Protocol/LoginMessage.hpp"
#include "Mu/Recording/Recording.hpp"

namespace mu::app {

namespace core = nexum::core;

namespace {

constexpr std::string_view kVersion = "--version";
constexpr std::string_view kFrames = "--frames";
constexpr std::string_view kGpuDriver = "--gpu-driver";
constexpr std::string_view kCapture = "--capture";
constexpr std::string_view kConnect = "--connect";
constexpr std::string_view kAccount = "--account";
constexpr std::string_view kServer = "--server";
constexpr std::string_view kCharacter = "--character";
constexpr std::string_view kWorldSeconds = "--world-seconds";
constexpr std::string_view kRecord = "--record";
constexpr std::string_view kServerVersion = "--server-version";
constexpr std::string_view kReplay = "--replay";
constexpr std::string_view kAuthoring = "--authoring";
constexpr std::string_view kMap = "--map";
constexpr std::string_view kAt = "--at";
constexpr std::string_view kGround = "--ground";
constexpr std::string_view kWalk = "--walk";
constexpr std::string_view kCache = "--cache";
constexpr std::string_view kModel = "--model";
constexpr std::string_view kTextures = "--textures";
constexpr std::string_view kUserFolder = "--user-folder";
constexpr std::string_view kTools = "--tools";
constexpr std::string_view kParts = "--parts";

// The options the player build refuses (INV-19).
constexpr std::array<std::string_view, 15> kDevelopmentOnly{
    kCapture, kRecord, kServerVersion, kReplay,   kAuthoring,  kMap,   kAt,   kGround,
    kWalk,    kCache,  kModel,         kTextures, kUserFolder, kTools, kParts};

constexpr std::string_view kDevelopmentUsage =
    "Usage: MuClient [--frames N] [--gpu-driver vulkan|direct3d12|metal]\n"
    "                [--connect HOST:PORT --account NAME [--server ID] [--character NAME]\n"
    "                 [--world-seconds N] [--record FILE.mucap [--server-version TEXT]]]\n"
    "       MuClient --replay FILE.mucap [--frames N] [--gpu-driver vulkan|direct3d12|metal]\n"
    "       MuClient --authoring --cache FOLDER [--model NAME] [--textures NAME]... [--frames N]\n"
    "                [--user-folder FOLDER] [--gpu-driver vulkan|direct3d12|metal]\n"
    "       MuClient --authoring --map --cache FOLDER [--frames N] [--user-folder FOLDER]\n"
    "                [--gpu-driver vulkan|direct3d12|metal]\n"
    "                [--at X,Y\n"
    "                 | --connect HOST:PORT --account NAME [--server ID] [--character NAME]\n"
    "                 [--world-seconds N] [--record FILE.mucap [--server-version TEXT]]\n"
    "                 [--walk X,Y]...\n"
    "                 | --replay FILE.mucap]\n"
    "       MuClient --capture FILE.png [--gpu-driver vulkan|direct3d12|metal]\n"
    "                [--authoring [--cache FOLDER --model NAME [--textures NAME]... | --tools]]\n"
    "       MuClient --capture FILE.png --authoring --parts [--gpu-driver vulkan|direct3d12|metal]\n"
    "       MuClient --capture FILE.png --authoring --map [--ground --cache FOLDER [--at X,Y]]\n"
    "                [--gpu-driver vulkan|direct3d12|metal]\n"
    "       MuClient --version\n"
    "With --connect, the password of the account is typed in the terminal, and it does not show.\n"
    "With --authoring, NAME is a path in the cache without its first folder, such as monster/monster01 for\n"
    "the model and monster for the textures. Without --model, the viewer opens without a model; without\n"
    "--textures, the textures of each model are looked for in the folder of the model. The arrangement of\n"
    "the windows of the tools is kept in the user folder of MuClient, or in the FOLDER of --user-folder.\n"
    "With --map, the map tool opens in place of the model viewer, with the maps of the cache in 3D and seen\n"
    "from above, and with --connect or --replay also the character and the objects around it. When the "
    "session\n"
    "ends, the window stays open, unless --frames or --world-seconds said when to end. With --walk, once "
    "for\n"
    "each cell, the character goes from one cell to the next, and around them again, until the program "
    "ends.\n"
    "With --at, the camera starts over that cell of the map, and not over its middle.\n"
    "With --capture, one scene is drawn without a window into FILE.png: the test card, or with --authoring\n"
    "the proof scene of the model viewer, with --tools under the tools of the viewer, or the model of "
    "--model\n"
    "as the viewer starts showing it; with --parts, the puppet of the proof scene in parts over a "
    "skeleton;\n"
    "with --map, the proof scene of the map tool, without a cache and without a session, or with --ground "
    "only\n"
    "the ground of the first map of the cache.\n";
constexpr std::string_view kPlayerUsage =
    "Usage: MuClient [--frames N] [--gpu-driver vulkan|direct3d12|metal]\n"
    "                [--connect HOST:PORT --account NAME [--server ID] [--character NAME]\n"
    "                 [--world-seconds N]]\n"
    "       MuClient --version\n"
    "With --connect, the password of the account is typed in the terminal, and it does not show.\n";

// The whole number that is all of the text, when it fits in Number: no sign, no spaces, no other characters.
template <typename Number>
[[nodiscard]] std::optional<Number> ParseWhole(std::string_view text) {
    Number value{};
    if (text.empty()) {
        return std::nullopt;
    }
    // from_chars reads between two pointers, so the text needs no null at its end.
    const char* const first = std::to_address(text.begin());
    const char* const last = std::to_address(text.end());
    const auto [end, error] = std::from_chars(first, last, value);
    if (error != std::errc{} || end != last) {
        return std::nullopt;
    }
    return value;
}

[[nodiscard]] core::Result<std::uint32_t> ParseCount(std::string_view option, std::string_view text) {
    if (const auto count = ParseWhole<std::uint32_t>(text); count && *count > 0) {
        return *count;
    }
    return core::MakeError(std::string(option) + " needs a whole number from 1 to 4294967295, not '" +
                           std::string(text) + "'");
}

[[nodiscard]] core::Result<std::string> ParseCapturePath(std::string_view text) {
    if (text.empty()) {
        return core::MakeError("--capture needs the path of a PNG file");
    }
    return std::string(text);
}

// "HOST:PORT", with a port from 1 to 65535. The host is looked up when the connection opens.
[[nodiscard]] core::Result<ServerAddress> ParseServerAddress(std::string_view text) {
    const std::size_t colon = text.rfind(':');
    if (colon != std::string_view::npos && colon > 0) {
        const std::string_view host = text.substr(0, colon);
        const auto port = ParseWhole<std::uint16_t>(text.substr(colon + 1));
        if (host.find(':') == std::string_view::npos && port && *port > 0) {
            return ServerAddress{.host = std::string(host), .port = *port};
        }
    }
    return core::MakeError(
        "--connect needs HOST:PORT, such as 127.0.0.1:" + std::to_string(protocol::kConnectServerPort) +
        ", not '" + std::string(text) + "'");
}

// The account goes into the login, which holds at most 10 bytes (section 6.6 of the protocol spec).
[[nodiscard]] core::Result<std::string> ParseAccount(std::string_view text) {
    if (!text.empty() && text.size() <= protocol::kLongestUser) {
        return std::string(text);
    }
    return core::MakeError("--account needs a name of 1 to " + std::to_string(protocol::kLongestUser) +
                           " bytes, not '" + std::string(text) + "'");
}

[[nodiscard]] core::Result<std::uint16_t> ParseServerId(std::string_view text) {
    if (const auto id = ParseWhole<std::uint16_t>(text)) {
        return *id;
    }
    return core::MakeError("--server needs a whole number from 0 to 65535, not '" + std::string(text) + "'");
}

[[nodiscard]] core::Result<std::string> ParseCharacter(std::string_view text) {
    if (text.empty()) {
        return core::MakeError("--character needs the name of a character");
    }
    return std::string(text);
}

// The file of --record or --replay.
[[nodiscard]] core::Result<std::string> ParseRecordingPath(std::string_view option, std::string_view text) {
    if (text.empty()) {
        return core::MakeError(std::string(option) + " needs the path of a .mucap file");
    }
    return std::string(text);
}

// The version of the server goes into a text of the header of the recording, which holds at most 64 bytes.
[[nodiscard]] core::Result<std::string> ParseServerVersion(std::string_view text) {
    if (!text.empty() && text.size() <= recording::kLongestText) {
        return std::string(text);
    }
    return core::MakeError("--server-version needs a text of 1 to " +
                           std::to_string(recording::kLongestText) + " bytes, not '" + std::string(text) +
                           "'");
}

[[nodiscard]] core::Result<std::string> ParseCachePath(std::string_view text) {
    if (text.empty()) {
        return core::MakeError("--cache needs the path of the folder of the cache");
    }
    return std::string(text);
}

// "X,Y", a cell that the server can name.
[[nodiscard]] core::Result<nexum::gridrpg::GridCell> ParseCell(std::string_view option,
                                                               std::string_view text) {
    if (const std::size_t comma = text.find(','); comma != std::string_view::npos) {
        const auto x = ParseWhole<std::uint8_t>(text.substr(0, comma));
        const auto y = ParseWhole<std::uint8_t>(text.substr(comma + 1));
        if (x && y) {
            return nexum::gridrpg::GridCell{.x = *x, .y = *y};
        }
    }
    return core::MakeError(std::string(option) +
                           " needs a cell X,Y, with each number from 0 to 255, such as 135,125, not '" +
                           std::string(text) + "'");
}

[[nodiscard]] core::Result<std::string> ParseUserFolder(std::string_view text) {
    if (text.empty()) {
        return core::MakeError("--user-folder needs the path of a folder");
    }
    return std::string(text);
}

// The name of a model, as the export of the importer takes it.
[[nodiscard]] core::Result<std::string> ParseModel(std::string_view text) {
    if (auto path = assets::ModelPathOfName(text, kModel); !path) {
        return tl::unexpected(path.error());
    }
    return std::string(text);
}

[[nodiscard]] core::Error GivenTwice(std::string_view option) {
    return core::Error{std::string(option) + " was given twice"};
}

// Keeps the value that `parse()` reads, once: a second value of the same option is refused before it is read.
template <typename Value, typename Parse>
[[nodiscard]] core::Result<void> ReadOnce(std::optional<Value>& field, std::string_view option,
                                          Parse&& parse) {
    if (field) {
        return tl::unexpected(GivenTwice(option));
    }
    auto value = parse();
    if (!value) {
        return tl::unexpected(value.error());
    }
    field = std::move(*value);
    return {};
}

[[nodiscard]] core::Result<void> ReadFrames(std::string_view value, ClientOptions& options) {
    return ReadOnce(options.frameLimit, kFrames, [&] { return ParseCount(kFrames, value); });
}

[[nodiscard]] core::Result<void> ReadGpuDriver(std::string_view value, ClientOptions& options) {
    return ReadOnce(options.gpuBackend, kGpuDriver, [&] { return nexum::render::ParseGpuBackend(value); });
}

[[nodiscard]] core::Result<void> ReadCapture(std::string_view value, ClientOptions& options) {
    return ReadOnce(options.capturePath, kCapture, [&] { return ParseCapturePath(value); });
}

[[nodiscard]] core::Result<void> ReadConnect(std::string_view value, ClientOptions& options) {
    return ReadOnce(options.connectServer, kConnect, [&] { return ParseServerAddress(value); });
}

[[nodiscard]] core::Result<void> ReadAccount(std::string_view value, ClientOptions& options) {
    return ReadOnce(options.account, kAccount, [&] { return ParseAccount(value); });
}

[[nodiscard]] core::Result<void> ReadServer(std::string_view value, ClientOptions& options) {
    return ReadOnce(options.serverId, kServer, [&] { return ParseServerId(value); });
}

[[nodiscard]] core::Result<void> ReadCharacter(std::string_view value, ClientOptions& options) {
    return ReadOnce(options.character, kCharacter, [&] { return ParseCharacter(value); });
}

[[nodiscard]] core::Result<void> ReadWorldSeconds(std::string_view value, ClientOptions& options) {
    return ReadOnce(options.worldSeconds, kWorldSeconds, [&] { return ParseCount(kWorldSeconds, value); });
}

[[nodiscard]] core::Result<void> ReadRecord(std::string_view value, ClientOptions& options) {
    return ReadOnce(options.recordPath, kRecord, [&] { return ParseRecordingPath(kRecord, value); });
}

[[nodiscard]] core::Result<void> ReadServerVersion(std::string_view value, ClientOptions& options) {
    return ReadOnce(options.serverVersion, kServerVersion, [&] { return ParseServerVersion(value); });
}

[[nodiscard]] core::Result<void> ReadReplay(std::string_view value, ClientOptions& options) {
    return ReadOnce(options.replayPath, kReplay, [&] { return ParseRecordingPath(kReplay, value); });
}

[[nodiscard]] core::Result<void> ReadCache(std::string_view value, ClientOptions& options) {
    return ReadOnce(options.cachePath, kCache, [&] { return ParseCachePath(value); });
}

[[nodiscard]] core::Result<void> ReadModel(std::string_view value, ClientOptions& options) {
    return ReadOnce(options.model, kModel, [&] { return ParseModel(value); });
}

[[nodiscard]] core::Result<void> ReadAt(std::string_view value, ClientOptions& options) {
    return ReadOnce(options.at, kAt, [&] { return ParseCell(kAt, value); });
}

[[nodiscard]] core::Result<void> ReadUserFolder(std::string_view value, ClientOptions& options) {
    return ReadOnce(options.userFolder, kUserFolder, [&] { return ParseUserFolder(value); });
}

// Each --textures adds a folder, after those given before it.
[[nodiscard]] core::Result<void> ReadTextures(std::string_view value, ClientOptions& options) {
    auto path = assets::TextureFolderPathOf(value);
    if (!path) {
        return core::MakeError("--textures needs the name of a folder of textures in the cache: " +
                               path.error().message);
    }
    options.textureFolders.push_back(std::move(*path));
    return {};
}

// Each --walk adds a cell, after those given before it.
[[nodiscard]] core::Result<void> ReadWalk(std::string_view value, ClientOptions& options) {
    const auto cell = ParseCell(kWalk, value);
    if (!cell) {
        return tl::unexpected(cell.error());
    }
    if (options.walkPoints.size() == kMostWalkPoints) {
        return core::MakeError("--walk takes at most " + std::to_string(kMostWalkPoints) +
                               " cells, one each time it is given");
    }
    options.walkPoints.push_back(*cell);
    return {};
}

// An option that takes one value, and the function that reads it.
struct ValueOption {
    std::string_view name;
    core::Result<void> (*read)(std::string_view value, ClientOptions& options);
};

constexpr std::array<ValueOption, 17> kValueOptions{{
    {.name = kFrames, .read = ReadFrames},
    {.name = kGpuDriver, .read = ReadGpuDriver},
    {.name = kCapture, .read = ReadCapture},
    {.name = kConnect, .read = ReadConnect},
    {.name = kAccount, .read = ReadAccount},
    {.name = kServer, .read = ReadServer},
    {.name = kCharacter, .read = ReadCharacter},
    {.name = kWorldSeconds, .read = ReadWorldSeconds},
    {.name = kRecord, .read = ReadRecord},
    {.name = kServerVersion, .read = ReadServerVersion},
    {.name = kReplay, .read = ReadReplay},
    {.name = kCache, .read = ReadCache},
    {.name = kModel, .read = ReadModel},
    {.name = kTextures, .read = ReadTextures},
    {.name = kUserFolder, .read = ReadUserFolder},
    {.name = kAt, .read = ReadAt},
    {.name = kWalk, .read = ReadWalk},
}};

// An option that takes no value, and the field it sets.
struct FlagOption {
    std::string_view name;
    bool ClientOptions::* field;
};

constexpr std::array<FlagOption, 5> kFlagOptions{{
    {.name = kAuthoring, .field = &ClientOptions::authoring},
    {.name = kMap, .field = &ClientOptions::map},
    {.name = kGround, .field = &ClientOptions::ground},
    {.name = kTools, .field = &ClientOptions::tools},
    {.name = kParts, .field = &ClientOptions::parts},
}};

// The option of this build with this name, before its value is read: null for an option that takes no value
// (kFlagOptions).
[[nodiscard]] core::Result<const ValueOption*> FindOption(std::string_view option, BuildKind build) {
    if (option == kVersion) {
        return core::MakeError("--version comes alone, without other options");
    }
    if (build == BuildKind::Player && std::ranges::find(kDevelopmentOnly, option) != kDevelopmentOnly.end()) {
        return core::MakeError(std::string(option) + " exists only in the development build");
    }
    if (std::ranges::find(kFlagOptions, option, &FlagOption::name) != kFlagOptions.end()) {
        return static_cast<const ValueOption*>(nullptr);
    }
    const auto known = std::ranges::find(kValueOptions, option, &ValueOption::name);
    if (known == kValueOptions.end()) {
        return core::MakeError("unknown option '" + std::string(option) + "'");
    }
    return &*known;
}

// The replay plays a recording without a server, so nothing goes to the world, and nothing else is recorded
// or drawn.
[[nodiscard]] core::Result<void> CheckReplay(const ClientOptions& options) {
    if (!options.replayPath) {
        return {};
    }
    const std::array<std::pair<bool, std::string_view>, 7> withoutReplay{{
        {options.connectServer.has_value(), kConnect},
        {options.account.has_value(), kAccount},
        {options.serverId.has_value(), kServer},
        {options.character.has_value(), kCharacter},
        {options.worldSeconds.has_value(), kWorldSeconds},
        {options.recordPath.has_value(), kRecord},
        {options.capturePath.has_value(), kCapture},
    }};
    for (const auto& [given, name] : withoutReplay) {
        if (given) {
            return core::MakeError("--replay plays a recording without a server, so it comes without " +
                                   std::string(name));
        }
    }
    return {};
}

// The proof scene of the viewer with its tools (CA-15 of slice 5): the window always shows the tools, and the
// puppet of the proof scene needs no cache.
[[nodiscard]] core::Result<void> CheckTools(const ClientOptions& options) {
    if (!options.capturePath) {
        return core::MakeError(
            "--tools draws the tools over the proof scene of the viewer in a capture, so it "
            "comes with --capture; the window always shows them");
    }
    const std::array<std::pair<bool, std::string_view>, 3> cacheOptions{{
        {options.cachePath.has_value(), kCache},
        {options.model.has_value(), kModel},
        {!options.textureFolders.empty(), kTextures},
    }};
    for (const auto& [given, name] : cacheOptions) {
        if (given) {
            return core::MakeError(
                "--tools draws the proof scene of the viewer, a model of its own, so it comes "
                "without " +
                std::string(name));
        }
    }
    return {};
}

// The proof scene of the viewer in parts (CA-07 of slice 6): a capture of the puppet of its own, which needs
// no cache, and without the tools, so the image is the one of slice 4.
[[nodiscard]] core::Result<void> CheckParts(const ClientOptions& options) {
    if (!options.capturePath) {
        return core::MakeError(
            "--parts draws the proof scene of the viewer in parts in a capture, so it comes "
            "with --capture");
    }
    const std::array<std::pair<bool, std::string_view>, 4> otherScenes{{
        {options.cachePath.has_value(), kCache},
        {options.model.has_value(), kModel},
        {!options.textureFolders.empty(), kTextures},
        {options.tools, kTools},
    }};
    for (const auto& [given, name] : otherScenes) {
        if (given) {
            return core::MakeError(
                "--parts draws the proof scene of the viewer in parts, a model of its own without the tools, "
                "so it comes without " +
                std::string(name));
        }
    }
    return {};
}

// The capture draws without a window, so it has no arrangement of windows to read or to keep.
[[nodiscard]] core::Result<void> CheckCaptureKeepsNothing(const ClientOptions& options) {
    if (options.capturePath && options.userFolder) {
        return core::MakeError(
            "--capture draws one scene without a window, which keeps no arrangement, so it comes without " +
            std::string(kUserFolder));
    }
    return {};
}

// The map tool shows the maps of the cache in a window, in place of the model viewer (CA-15 of slice 8), so
// it takes neither what the viewer opens nor what its captures draw. It takes the options of a session, whose
// rules among themselves are those of the client without --authoring (CheckTogether). Its capture draws a
// proof scene with a map and a session of its own (CA-17 of slice 8), so it takes no cache here, but for the
// one whose ground --ground draws, and no session there.
[[nodiscard]] core::Result<void> CheckMap(const ClientOptions& options) {
    const std::array<std::pair<bool, std::string_view>, 4> viewerOptions{{
        {options.model.has_value(), kModel},
        {!options.textureFolders.empty(), kTextures},
        {options.tools, kTools},
        {options.parts, kParts},
    }};
    for (const auto& [given, name] : viewerOptions) {
        if (given) {
            return core::MakeError(
                "--map opens the map tool in place of the model viewer, so it comes without " +
                std::string(name));
        }
    }
    if (options.capturePath) {
        if (options.cachePath && !options.ground) {
            return core::MakeError("--capture with --map draws the proof scene of the map tool, with a map "
                                   "of its own, so it comes without " +
                                   std::string(kCache));
        }
        return CheckCaptureKeepsNothing(options);
    }
    if (!options.cachePath) {
        return core::MakeError("--map needs --cache, the folder of the converted cache");
    }
    return {};
}

// The model viewer reads only the cache, without a server, and draws in a window, or into the file of
// --capture. The map tool, which --map opens in its place, has its own rules, and may have a session.
[[nodiscard]] core::Result<void> CheckAuthoring(const ClientOptions& options) {
    if (!options.authoring) {
        if (options.map) {
            return core::MakeError(
                "--map opens the map tool of the authoring mode, so it comes with --authoring");
        }
        const std::array<std::pair<bool, std::string_view>, 6> viewerOptions{{
            {options.cachePath.has_value(), kCache},
            {options.model.has_value(), kModel},
            {!options.textureFolders.empty(), kTextures},
            {options.userFolder.has_value(), kUserFolder},
            {options.tools, kTools},
            {options.parts, kParts},
        }};
        for (const auto& [given, name] : viewerOptions) {
            if (given) {
                return core::MakeError(std::string(name) + " comes with --authoring, the model viewer");
            }
        }
        return {};
    }
    if (options.map) {
        return CheckMap(options);
    }
    const std::array<std::pair<bool, std::string_view>, 3> withoutServer{{
        {options.connectServer.has_value(), kConnect},
        {options.replayPath.has_value(), kReplay},
        {options.recordPath.has_value(), kRecord},
    }};
    for (const auto& [given, name] : withoutServer) {
        if (given) {
            return core::MakeError(
                "--authoring opens the model viewer without a server, so it comes without " +
                std::string(name));
        }
    }
    if (auto kept = CheckCaptureKeepsNothing(options); !kept) {
        return kept;
    }
    if (options.parts) {
        return CheckParts(options);
    }
    if (options.tools) {
        return CheckTools(options);
    }
    // Without a model of the cache, the capture draws the proof scene of the viewer, a model of its own
    // (CA-18 of slice 4).
    if (options.capturePath && !options.cachePath && !options.model && options.textureFolders.empty()) {
        return {};
    }
    if (!options.cachePath) {
        return core::MakeError("--authoring needs --cache, the folder of the converted cache");
    }
    // The window may open without a model, and open one while it runs (CA-13 of slice 5), but the capture
    // draws the model it was given.
    if (options.capturePath && !options.model) {
        return core::MakeError("--capture draws one model of the cache, so it needs --model, the name of the "
                               "model in the cache");
    }
    return {};
}

// The capture of the ground of a map of the cache, by itself (CA-20 of slice 10).
[[nodiscard]] core::Result<void> CheckGround(const ClientOptions& options) {
    if (!options.ground) {
        return {};
    }
    if (!options.map) {
        return core::MakeError("--ground draws the ground of the map tool, so it comes with --map");
    }
    if (!options.capturePath) {
        return core::MakeError(
            "--ground draws only the ground in a capture, so it comes with --capture; the window always "
            "shows it");
    }
    if (!options.cachePath) {
        return core::MakeError("--ground draws the ground of a map of the cache, so it needs --cache");
    }
    return {};
}

// Where the camera of the map tool starts. The reasons that leave no camera to place come first.
[[nodiscard]] core::Result<void> CheckAt(const ClientOptions& options) {
    if (!options.at) {
        return {};
    }
    if (!options.map) {
        return core::MakeError("--at says where the camera of the map tool looks, so it comes with --map");
    }
    if (options.capturePath && !options.ground) {
        return core::MakeError(
            "--at says where the camera over the ground looks, and the proof scene has a place of its own, "
            "so with --capture it comes with --ground");
    }
    const std::array<std::pair<bool, std::string_view>, 2> sessions{{
        {options.connectServer.has_value(), kConnect},
        {options.replayPath.has_value(), kReplay},
    }};
    for (const auto& [given, name] : sessions) {
        if (given) {
            return core::MakeError(
                "--at says where the camera looks, and with a session it follows the character, so it comes "
                "without " +
                std::string(name));
        }
    }
    return {};
}

// The character that goes around by itself is the one of a live session on the map tool, whose map the way is
// looked for in. The reasons that leave no session come before the session that is missing.
[[nodiscard]] core::Result<void> CheckWalk(const ClientOptions& options) {
    if (options.walkPoints.empty()) {
        return {};
    }
    if (!options.map) {
        return core::MakeError("--walk has the character walk on the map tool, so it comes with --map");
    }
    if (options.replayPath) {
        return core::MakeError(
            "--walk has the character walk, and in a replay it only repeats the recording, so it comes "
            "without --replay");
    }
    if (options.capturePath) {
        return core::MakeError(
            "--walk has the character of a session walk, and a capture has none, so it comes without "
            "--capture");
    }
    if (!options.connectServer) {
        return core::MakeError("--walk needs --connect, the server where the character walks");
    }
    return {};
}

// The options that only make sense together, or never together.
[[nodiscard]] core::Result<void> CheckTogether(const ClientOptions& options) {
    for (const auto check : {CheckWalk, CheckGround, CheckAt}) {
        if (auto checked = check(options); !checked) {
            return checked;
        }
    }
    if (auto authoring = CheckAuthoring(options); !authoring) {
        return authoring;
    }
    if (auto replay = CheckReplay(options); !replay) {
        return replay;
    }
    if (options.serverVersion && !options.recordPath) {
        return core::MakeError("--server-version comes with --record, the file of the recording");
    }
    if (options.capturePath && options.frameLimit) {
        return core::MakeError("--capture draws one scene without a window, so it comes without --frames");
    }
    if (options.capturePath && options.connectServer) {
        return core::MakeError("--capture draws one scene without a window, so it comes without --connect");
    }
    if (options.connectServer && !options.account) {
        return core::MakeError("--connect needs --account, the account of the login");
    }
    if (options.connectServer) {
        return {};
    }
    const std::array<std::pair<bool, std::string_view>, 5> worldOptions{{
        {options.account.has_value(), kAccount},
        {options.serverId.has_value(), kServer},
        {options.character.has_value(), kCharacter},
        {options.worldSeconds.has_value(), kWorldSeconds},
        {options.recordPath.has_value(), kRecord},
    }};
    for (const auto& [given, name] : worldOptions) {
        if (given) {
            return core::MakeError(std::string(name) + " comes with --connect, the Connect Server");
        }
    }
    return {};
}

} // namespace

std::string_view ClientUsage(BuildKind build) noexcept {
    return build == BuildKind::Development ? kDevelopmentUsage : kPlayerUsage;
}

core::Result<ClientOptions> ParseClientOptions(std::span<const std::string_view> arguments, BuildKind build) {
    ClientOptions options;
    const std::span<const std::string_view> given = arguments.empty() ? arguments : arguments.subspan(1);
    if (given.size() == 1 && given.front() == kVersion) {
        options.showVersion = true;
        return options;
    }
    for (std::size_t index = 0; index < given.size(); ++index) {
        const std::string_view name = given[index];
        auto option = FindOption(name, build);
        if (!option) {
            return tl::unexpected(option.error());
        }
        if (*option == nullptr) {
            bool& flag = options.*(std::ranges::find(kFlagOptions, name, &FlagOption::name)->field);
            if (flag) {
                return tl::unexpected(GivenTwice(name));
            }
            flag = true;
            continue;
        }
        if (index + 1 == given.size()) {
            return core::MakeError(std::string(name) + " needs a value");
        }
        ++index;
        if (auto read = (*option)->read(given[index], options); !read) {
            return tl::unexpected(read.error());
        }
    }
    if (auto together = CheckTogether(options); !together) {
        return tl::unexpected(together.error());
    }
    return options;
}

core::Result<session::SessionOptions> MakeSessionOptions(const ClientOptions& options, std::string password) {
    const auto refuse = [&password](std::string reason) {
        std::ranges::fill(password, '\0');
        password.clear();
        return core::MakeError(std::move(reason));
    };
    if (!options.connectServer || !options.account) {
        return refuse("the way to the world needs --connect and --account");
    }
    if (password.empty()) {
        return refuse("the password is empty");
    }
    if (password.size() > protocol::kLongestPassword) {
        // The login holds at most 20 bytes of password (section 6.6 of the protocol spec).
        return refuse("the password has more than " + std::to_string(protocol::kLongestPassword) +
                      " bytes, and the login holds no more");
    }
    session::SessionOptions session;
    session.connectServerHost = options.connectServer->host;
    session.connectServerPort = options.connectServer->port;
    session.account = *options.account;
    session.password = std::move(password);
    session.serverId = options.serverId;
    session.character = options.character.value_or(std::string{});
    return session;
}

} // namespace mu::app
