// Asks the OpenMU test server for one walk that is wrong on purpose (CA-19 of slice 9), so that its log has
// the warning that server_log.py has to see. The character enters the world of Lorencia and asks to walk from
// a cell that is 6 cells away from its own, more than the server lets pass outside a walk, which is 5
// (section 8.2 of the protocol spec of the knowledge center, docs/specs/protocolo/protocolo-106-3-m2.md). The
// server keeps its own position, writes the warning and corrects the client, and this program ends well when
// the correction comes. MuClient never asks for that: a request of it starts on the cell where the character
// is.
//
// The cell and the first step come from the map of the cache, because the server refuses a blocked step
// before it looks at where the walk starts, and that refusal has no warning. It asks only once: the server
// counts each of these as a cheat, and enough of them would ban the account until it starts again.
//
// openmu_wrong_walk HOST:PORT ACCOUNT CACHE
//
// ACCOUNT is one of the test accounts of the -demo mode, whose password is its own name. CACHE is the folder
// of a cache made by muimport.

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Mu/App/ClientOptions.hpp"
#include "Mu/Assets/CacheNames.hpp"
#include "Mu/ModuleIdentity.hpp"
#include "Mu/Online/LiveServer.hpp"
#include "Mu/Online/NetworkTransport.hpp"
#include "Mu/Online/OnlineClient.hpp"
#include "Mu/Session/Session.hpp"
#include "Mu/World/MapAttributes.hpp"
#include "Mu/World/MapFolders.hpp"
#include "Mu/World/WalkCommand.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/AssetLoading/FolderSource.hpp"
#include "Nexum/Assets/CellField.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/LogLine.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Debug/TerminalLogSink.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/Platform/FailureReports.hpp"
#include "Nexum/Platform/Wait.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "Nexum/Time/TickClock.hpp"

namespace {

namespace core = nexum::core;
using mu::online::OnlineClient;
using mu::online::OnlineStatus;
using mu::world::WalkCommand;
using nexum::gridrpg::AttributeGrid;
using nexum::gridrpg::GridCell;
using nexum::time::Seconds;

constexpr nexum::debug::LogCategory kWrongWalk{"wrong-walk"};
constexpr int kUsageError = 2;
// The program gives up after this long, from the start to the correction.
constexpr Seconds kPatience{30.0};
constexpr std::uint16_t kLorencia = 0;
constexpr std::uint32_t kUsualGrid = 1;
// How far from the character the walk starts.
constexpr std::int32_t kFar = 6;

[[nodiscard]] core::Result<AttributeGrid> ReadLorencia(const std::filesystem::path& cache) {
    auto source = nexum::asset_loading::FolderSource::Open(cache);
    if (!source) {
        return core::MakeError("could not open the cache: " + source.error().message);
    }
    nexum::assets::Vfs vfs;
    if (auto mounted = vfs.Mount(std::move(*source), 0); !mounted) {
        return core::MakeError("could not mount the cache: " + mounted.error().message);
    }
    constexpr std::size_t kMapSide = 256;
    const std::string path =
        mu::assets::AttributeGridCacheName(mu::world::MapFolderOf(kLorencia), kUsualGrid);
    const auto bytes = vfs.Read(path, nexum::assets::kCellFieldHeaderSize + (kMapSide * kMapSide));
    if (!bytes) {
        return core::MakeError("the cache has no " + path + ": " + bytes.error().message);
    }
    auto field = nexum::assets::ParseCellField(*bytes);
    if (!field) {
        return core::MakeError(path + " of the cache is not valid: " + field.error().message);
    }
    return AttributeGrid::FromValues(field->columns, field->rows, std::move(field->cells));
}

// One step toward the character, from a cell that far from it, over cells that the server lets be walked on.
[[nodiscard]] core::Result<WalkCommand> WalkFromFar(const AttributeGrid& map, GridCell hero) {
    constexpr std::array<GridCell, 4> kSides{
        {{.x = 1, .y = 0}, {.x = -1, .y = 0}, {.x = 0, .y = 1}, {.x = 0, .y = -1}}};
    for (const GridCell side : kSides) {
        const GridCell from{.x = hero.x + (side.x * kFar), .y = hero.y + (side.y * kFar)};
        const GridCell to{.x = from.x - side.x, .y = from.y - side.y};
        if (map.IsWalkable(from, mu::world::kServerWalkRule) &&
            map.IsWalkable(to, mu::world::kServerWalkRule)) {
            return WalkCommand::Through(std::array{from, to});
        }
    }
    return core::MakeError("no walk may start that far from the character");
}

void SayWhatWasAsked(nexum::debug::Logger& log, const WalkCommand& walk, GridCell hero) {
    nexum::debug::LogLine line;
    line.Append("asked for a walk from (")
        .AppendNumber(walk.Source().x)
        .Append(", ")
        .AppendNumber(walk.Source().y)
        .Append("), with the character at (")
        .AppendNumber(static_cast<std::uint64_t>(hero.x))
        .Append(", ")
        .AppendNumber(static_cast<std::uint64_t>(hero.y))
        .Append(")");
    log.Info(kWrongWalk, line.View());
}

// The session, from the start to the correction of the only request.
[[nodiscard]] core::Result<void> AskAndWait(mu::session::SessionOptions options, const AttributeGrid& map,
                                            nexum::debug::Logger& log) {
    mu::online::NetworkTransport transport;
    mu::online::LiveServer server(std::move(options), transport, log);
    OnlineClient client(server, log, std::nullopt);
    const nexum::time::MonotonicClock clock;
    client.Start(clock.Elapsed());
    bool hasAsked = false;
    for (Seconds now = clock.Elapsed(); now < kPatience; now = clock.Elapsed()) {
        client.TakeEvents(now);
        client.AdvanceClock(now);
        client.Tick(now);
        if (client.Status(now) == OnlineStatus::Failed) {
            return core::MakeError("the session ended before the correction");
        }
        const mu::world::Hero& hero = client.View().HeroState();
        // The server has the character on the map only when it shows them there.
        if (!hasAsked && hero.loaded && client.View().Find(hero.id) != nullptr) {
            if (hero.map != kLorencia) {
                return core::MakeError("the character is not in Lorencia");
            }
            const GridCell cell = mu::world::GridCellOf(hero.position);
            const auto walk = WalkFromFar(map, cell);
            if (!walk) {
                return tl::unexpected(walk.error());
            }
            if (!server.Walk(*walk, now)) {
                return core::MakeError("the walk did not leave");
            }
            SayWhatWasAsked(log, *walk, cell);
            hasAsked = true;
        }
        if (client.CorrectionsOfHero() > 0) {
            return {};
        }
        nexum::platform::WaitFor(nexum::time::kTickDuration);
    }
    return core::MakeError(hasAsked ? "the server did not correct the walk in time"
                                    : "the character did not enter the world in time");
}

[[nodiscard]] core::Result<void> Run(const mu::app::ClientOptions& options,
                                     const std::filesystem::path& cache, nexum::debug::Logger& log) {
    const auto map = ReadLorencia(cache);
    if (!map) {
        return tl::unexpected(map.error());
    }
    // The password of a test account is its name.
    auto session = mu::app::MakeSessionOptions(options, options.account.value_or(""));
    if (!session) {
        return tl::unexpected(session.error());
    }
    return AskAndWait(std::move(*session), *map, log);
}

} // namespace

int main(int argc, char* argv[]) {
    nexum::platform::WriteFailuresAsTextWhenAsked();
    nexum::debug::TerminalLogSink sink;
    nexum::debug::Logger log{sink};
    const std::vector<std::string_view> arguments(argv, argv + argc);
    if (arguments.size() != 4) {
        log.Error(kWrongWalk, "Usage: openmu_wrong_walk HOST:PORT ACCOUNT CACHE");
        return kUsageError;
    }
    const std::array<std::string_view, 5> asked{arguments[0], "--connect", arguments[1], "--account",
                                                arguments[2]};
    const auto options = mu::app::ParseClientOptions(asked, mu::BuildKind::Development);
    if (!options) {
        log.Error(kWrongWalk, options.error().message);
        return kUsageError;
    }
    if (const auto done = Run(*options, std::filesystem::path(arguments[3]), log); !done) {
        log.Error(kWrongWalk, done.error().message);
        return 1;
    }
    log.Info(kWrongWalk, "the server corrected the wrong walk");
    return 0;
}
