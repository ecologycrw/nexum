#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "Mu/ModuleIdentity.hpp"
#include "Mu/Session/Session.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/Render/GpuBackend.hpp"

namespace mu::app {

// How many times --walk may come.
inline constexpr std::size_t kMostWalkPoints = 32;

// Where the Connect Server listens.
struct ServerAddress {
    std::string host;
    std::uint16_t port = 0;

    friend bool operator==(const ServerAddress&, const ServerAddress&) = default;
};

// What the command line of MuClient asks for.
struct ClientOptions {
    // --version: write the version and the build kind, and end without opening a window.
    bool showVersion = false;
    // --frames N: end with success after N frames. Empty: run until the window is closed.
    std::optional<std::uint32_t> frameLimit;
    // --gpu-driver NAME: use only this backend (CA-06 of specs/0000-fundacao/spec.md). Empty: the order of
    // the system.
    std::optional<nexum::render::GpuBackend> gpuBackend;
    // --capture FILE: write a scene to this PNG file without opening a window, and end: the proof scene of
    // the foundation (CA-07), or, with --authoring, the proof scene of the model viewer or the model of
    // --model (CA-18 of slice 4), or, with --map too, the proof scene of the map tool (CA-17 of slice 8) or,
    // with --ground, the ground by itself, of a proof scene or of a map of the cache (CA-23 and CA-20 of
    // slice 10). Only the development build has it.
    std::optional<std::string> capturePath;

    // The way to the world (specs/0001-rede-ate-o-mundo/spec.md). The password is typed in the terminal,
    // never given on the command line (CA-12).
    // --connect HOST:PORT: the Connect Server. It comes with --account.
    std::optional<ServerAddress> connectServer;
    // --account NAME: the account of the login.
    std::optional<std::string> account;
    // --server ID: the server of the list to choose. Empty: the first of the list.
    std::optional<std::uint16_t> serverId;
    // --character NAME: the character to choose. Empty: the first of the list.
    std::optional<std::string> character;
    // --world-seconds N: end with success after N seconds in the world. Empty: stay until the window is
    // closed.
    std::optional<std::uint32_t> worldSeconds;

    // The recording and the replay of a session (specs/0002-gravacao-e-replay/spec.md, CA-08). Only the
    // development build has them.
    // --record FILE: record the session in the world to this .mucap file. It comes with --connect.
    std::optional<std::string> recordPath;
    // --server-version TEXT: the version of the server, for the header of the recording, with 1 to 64 bytes.
    // It comes with --record. Empty: the header says "unknown".
    std::optional<std::string> serverVersion;
    // --replay FILE: play this .mucap recording without a server. It comes without the options of the way to
    // the world, without --record and without --capture.
    std::optional<std::string> replayPath;

    // The model viewer of the authoring mode (specs/0004-visualizador/spec.md, CA-15). Only the development
    // build has them.
    // --authoring, without a value: open the model viewer in place of the foundation screen. It comes with
    // --cache, and, without --map, without a server: no --connect, --replay or --record. With --capture, it
    // captures the model of --cache and --model, or, without them and --textures, the proof scene of the
    // viewer.
    bool authoring = false;
    // --map, without a value: open the map tool in place of the model viewer, with the maps of the cache seen
    // from above (specs/0008-mapa-em-2d/spec.md, CA-15). It comes with --authoring and --cache, and without
    // what the viewer opens and draws (--model, --textures, --tools and --parts). It may come with a session,
    // live or recorded: the options of the way to the world, --record, --server-version and --replay, with
    // the same rules among them as without --authoring. With --capture, it draws the proof scene of the map
    // tool, a map and a session of its own (CA-17), so it comes without --cache and without all of those,
    // but for --ground.
    bool map = false;
    // --at X,Y: the cell that the camera over the ground in 3D looks at when a map opens
    // (specs/0010-chao-em-3d/spec.md, CA-20). Each number goes from 0 to 255; past the edge of a smaller map,
    // the nearest cell counts. It comes with --map, without a session, whose character says where the camera
    // looks, and, with --capture, only with --ground and --cache. Empty: the middle of the map.
    std::optional<nexum::gridrpg::GridCell> at;
    // --ground, without a value: the capture draws only the ground, without the tools, always with the light
    // of MuMain on the slopes (Mu/MapTool/GroundCapture.hpp): of the first map of --cache, or, without it, of
    // a proof scene of its own. It comes with --map and --capture; the window always shows the ground.
    bool ground = false;
    // --walk X,Y, from once to kMostWalkPoints times: the cells of the map tool that the character of the
    // session goes around, in the order given and again from the first one, until the program ends
    // (Mu/MapTool/WalkRound.hpp, CA-16 of slice 9). Each number goes from 0 to 255, the cells that the
    // server can name. It comes with --map and --connect, and without --replay and --capture. Empty: nobody
    // walks but by the clicks.
    std::vector<nexum::gridrpg::GridCell> walkPoints;
    // --cache FOLDER: the folder of the converted cache, the only one the authoring tools read. It comes with
    // --authoring.
    std::optional<std::string> cachePath;
    // --model NAME: the model to open, by its path in the cache without the folder of the models and without
    // the ending (monster/monster01), as mu::assets::ModelPathOf accepts it. It comes with --authoring.
    // Empty: the viewer opens without a model (CA-13 of slice 5), but a capture of the cache needs it.
    std::optional<std::string> model;
    // --textures NAME, once or more: the folders of textures where the textures of the materials of every
    // model are looked for, in the order given, as mu::assets::TextureFolderPathOf gives their paths in the
    // cache (textures/monster). Empty: the folder of each model (mu::assets::TextureFolderOfModel). It comes
    // with
    // --authoring.
    std::vector<std::string> textureFolders;
    // --user-folder FOLDER: the folder where the window of the viewer, or of the map tool, reads and writes
    // the arrangement of its panels, in place of the user folder of the program that the system gives
    // (nexum::platform::UserFolder), so the tests never touch the arrangement of the developer (CA-08 of
    // slice 5). It comes with --authoring, and without --capture, which keeps nothing.
    std::optional<std::string> userFolder;
    // --tools, without a value: the capture draws the proof scene of the viewer with the tools of the viewer
    // over it, as the window shows them (CA-15 of slice 5). It comes with --authoring and --capture, and
    // without --cache, --model and --textures; the window always shows the tools.
    bool tools = false;
    // --parts, without a value: the capture draws the puppet of the proof scene of the viewer in parts, a
    // skeleton without meshes and the parts over its pose (CA-07 of slice 6). It comes with --authoring and
    // --capture, and without --cache, --model, --textures and --tools.
    bool parts = false;

    // True when the client goes to the world.
    [[nodiscard]] bool Online() const noexcept { return connectServer.has_value(); }
};

// How to call MuClient in this kind of build, for the error output.
[[nodiscard]] std::string_view ClientUsage(BuildKind build) noexcept;

// Reads the command line (INV-12). The first argument is the name of the program. Each option comes at most
// once, but --textures, which comes once for each folder, and --walk, once for each cell; --version comes
// alone, the number of frames and of seconds goes from 1 to 4294967295, and --capture, which draws without a
// window, comes without --frames and without --connect. --connect comes with --account, and the other options
// of the way to the world, --record among them, come with --connect. --server-version comes with --record,
// and --replay without the way to the world, --record and --capture. --authoring comes with --cache, but with
// --capture, where all three of --cache, --model and --textures may be missing, or none, and, without --map,
// without --connect, --replay and --record; --cache, --model, --textures, --user-folder, --tools and --parts
// come with --authoring, and the names of the model and of the folders of textures must make paths of the
// cache; --user-folder comes without --capture, and --tools and --parts with --capture, without --cache,
// --model and --textures, and not together. --map comes with --authoring and --cache, or with --capture and
// without --cache, and always without --model, --textures, --tools and --parts; with it, --authoring takes a
// session, with the rules above, which leave none to --capture. --ground comes with --map and --capture, and
// --at with --map, without --connect and --replay, and with --capture only with --ground and --cache. --walk
// comes with --map and --connect, and without --replay and --capture. The player build refuses --capture,
// --record, --server-version, --replay, --authoring, --map, --at, --ground, --walk, --cache, --model,
// --textures, --user-folder, --tools and --parts (INV-19).
[[nodiscard]] nexum::core::Result<ClientOptions>
ParseClientOptions(std::span<const std::string_view> arguments, BuildKind build);

// The options of the session, from the command line and the password typed in the terminal. An empty password
// and one longer than the login holds are refused here, before any connection, without showing the password
// in the error (CA-12).
[[nodiscard]] nexum::core::Result<session::SessionOptions> MakeSessionOptions(const ClientOptions& options,
                                                                              std::string password);

} // namespace mu::app
