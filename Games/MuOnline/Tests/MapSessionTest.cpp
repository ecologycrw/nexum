// The map tool with a session (CA-15 of slice 8), in the window of MuClient (App/Private/MapApp.hpp), over
// the session that the program shares with the foundation screen (App/Private/ClientSession.hpp): the steps
// of the frame; a server in memory whose character enters the world, goes to another map, and whose session
// falls or ends; the live server over a transport in memory, recorded and then replayed; and the program
// closed with the network and a reading pending. No test needs a real server. The messages come from
// SessionMessages.hpp, with their sources. At the end, the map of the character that the tool gives to the
// client, whose orders need it, what becomes of a walk at the end of the session, and the character that goes
// around the points of --walk, with the summary of its walk in the log (slice 9). Last, the ground in 3D,
// whose tab the tool opens on, and a click on it (slice 10): the other cases use the tab of the map seen from
// above.
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

#include "ClientSession.hpp"
#include "MapApp.hpp"
#include "Mu/App/ClientOptions.hpp"
#include "Mu/Ground/GroundNumbers.hpp"
#include "Mu/Ground/GroundWater.hpp"
#include "Mu/MapTool/MapLayers.hpp"
#include "Mu/MapTool/MapTools.hpp"
#include "Mu/Online/NetworkTransport.hpp"
#include "Mu/Online/OnlineClient.hpp"
#include "Mu/Online/ServerAdapter.hpp"
#include "Mu/Online/Transport.hpp"
#include "Mu/Recording/Recording.hpp"
#include "Mu/Rules/HeroWalk.hpp"
#include "Mu/Session/Session.hpp"
#include "Mu/Session/SessionEpoch.hpp"
#include "Mu/World/EventQueue.hpp"
#include "Mu/World/WalkCommand.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/Net/LoopbackServer.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Platform/FileBytes.hpp"
#include "Nexum/Platform/Input.hpp"
#include "Nexum/Render/OverlayList.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/WindowTarget.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/TestSupport/OutputFolder.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "Nexum/Time/TickClock.hpp"
#include "RecordingTools.hpp"

#include "CameraOfThePlan.hpp"
#include "GroundTestCache.hpp"
#include "MapShell.hpp"
#include "MapTestCache.hpp"
#include "ProcessorLine.hpp"
#include "RecordingSeeds.hpp"
#include "ScriptedTransport.hpp"
#include "SessionMessages.hpp"
#include "ViewerSetup.hpp"
#include "ViewerShell.hpp"
#include "WalkingWorld.hpp"
#include "WorldEvents.hpp"

namespace {

namespace platform = nexum::platform;
using map_test_cache::GridFile;
using mu::app::ClientOptions;
using mu::app::ClientSession;
using mu::app::MapApp;
using mu::app::OnlineParts;
using mu::app::RecordingTools;
using mu::assets::AttributeGridNumbers;
using mu::online::OrderOutcome;
using mu::online::ServerState;
using nexum::assets::CacheResultKind;
using nexum::core::Vec2;
using nexum::gridrpg::GridCell;
using nexum::time::Seconds;
using platform::AppStatus;
using platform::EventKind;
using viewer_shell::Shows;
using world_events::kHero;
using world_events::kMonster;
using Lines = std::vector<std::string>;

constexpr AttributeGridNumbers kFirst{.folder = 1, .grid = 1};
constexpr AttributeGridNumbers kTenth{.folder = 10, .grid = 10};
// More frames than any test draws.
constexpr std::uint32_t kManyFrames = 4'000'000'000U;
constexpr std::string_view kStaysOpen =
    "the session is over, and the map tool stays open until somebody closes it";
constexpr std::string_view kStoppedReplay =
    "the replay stopped before the end of the recording, so it checked only a part of it";
constexpr std::string_view kAccount = "tester";
constexpr std::string_view kPassword = "pw-of-the-test";

// A server in memory: each frame takes the events that the test gave since the one before, and the test sets
// the state. It keeps the order in which the frame runs its steps.
class ServerInMemory final : public mu::online::ServerAdapter {
public:
    void Start(Seconds /*now*/) override { steps.emplace_back("start"); }

    void TakeEvents(Seconds /*now*/, mu::world::EventQueue& events) override {
        steps.emplace_back("take");
        for (const mu::world::WorldEvent& event : std::exchange(given, {})) {
            events.Push(CurrentEpoch(), event);
        }
    }

    void AdvanceClock(Seconds /*now*/) override { steps.emplace_back("clock"); }

    [[nodiscard]] bool TakesOrders() const noexcept override { return true; }

    [[nodiscard]] std::optional<mu::world::WalkCommand> TakeCommand() override { return std::nullopt; }

    [[nodiscard]] bool Walk(const mu::world::WalkCommand& command, Seconds /*now*/) override {
        steps.emplace_back("walk");
        walks.push_back(command);
        if (answersWalks) {
            const GridCell end = EndOf(command);
            given.emplace_back(mu::world::ObjectStartedWalking{
                .id = kHero,
                .source = command.Source(),
                .target = {static_cast<std::uint8_t>(end.x), static_cast<std::uint8_t>(end.y)}});
        }
        return true;
    }

    // The cell where a walk ends.
    [[nodiscard]] static GridCell EndOf(const mu::world::WalkCommand& command) {
        std::array<GridCell, mu::world::WalkCommand::kMostCells> room{};
        return command.CellsIn(room).back();
    }

    void TickEnded(const mu::world::WorldView& /*view*/, const mu::online::TickCounts& counts,
                   Seconds /*now*/) override {
        steps.emplace_back("applied");
        applied += counts.events;
        if (failsInTheNextTick) {
            state = ServerState::Failed;
            reason = "the tick of the test failed";
        }
    }

    [[nodiscard]] mu::session::SessionEpoch CurrentEpoch() const noexcept override {
        return mu::session::SessionEpoch{1};
    }
    [[nodiscard]] mu::online::ServerStatus Status() const noexcept override {
        return {.state = state, .reason = reason};
    }
    [[nodiscard]] std::string Summary(Seconds /*now*/) const override { return "a server in memory"; }

    [[nodiscard]] std::size_t Count(std::string_view step) const {
        return static_cast<std::size_t>(std::ranges::count(steps, step));
    }

    std::vector<mu::world::WorldEvent> given;
    ServerState state = ServerState::Connecting;
    std::string reason;
    Lines steps;
    std::vector<mu::world::WalkCommand> walks;
    // Whether the character walks each request whole, which the next frame hears.
    bool answersWalks = false;
    std::size_t applied = 0;
    // The next tick with events ends the session with an error, as in a replay that finds its difference.
    bool failsInTheNextTick = false;
};

[[nodiscard]] mu::session::SessionOptions SessionOptionsOf(const ClientOptions& options) {
    auto session = mu::app::MakeSessionOptions(options, std::string(kPassword));
    REQUIRE_MESSAGE(session.has_value(), (session ? "" : session.error().message));
    return std::move(*session);
}

// A drawing that shows nothing, so a frame does not wait for the screen.
[[nodiscard]] MapApp::FrameDrawing DrawsNothing() {
    return [](const auto& /*scene*/, const auto& /*tools*/) { return nexum::render::FrameOutcome::Shown; };
}

// The map tool in its window, over the cache of the two maps, with the session that a test gives. The folder
// of its files has the name of the test.
struct ToolOfTest {
    std::filesystem::path folder;
    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log{sink};
    gated_source::Gate gate;
    ClientOptions options;
    // The recording and the replay, which outlive the session.
    std::optional<RecordingTools> recording;
    std::unique_ptr<MapApp> app;
    // The first map of the cache, of a few cells unless the test makes a larger one.
    map_test_cache::CacheFile firstMap = GridFile(kFirst, 3, 2, {0, 1, 4, 5, 32, 127});
    // The other files of the first map, for its ground in 3D. With them, the tool stays on the tab of the
    // ground, where it opens; without them, the person goes to the one of the map seen from above.
    std::vector<map_test_cache::CacheFile> ground;
    // The client of the session, which the program owns.
    mu::online::OnlineClient* client = nullptr;
    // The time of the frames that the test runs at its own pace (FrameWithATick).
    double now = 100.0;

    explicit ToolOfTest(std::string_view name)
        : folder(nexum::test_support::FreshFolder("map_session", name)) {
        options.userFolder = folder.string();
    }

    // Opens the tool, of whose cache the reading of `held` waits for the gate.
    void Open(OnlineParts parts, std::string_view held = {}) {
        auto cache = std::make_unique<nexum::assets::Vfs>();
        std::vector<map_test_cache::CacheFile> files{
            map_test_cache::IndexFile({{CacheResultKind::CellField, map_test_cache::PathOf(kFirst)},
                                       {CacheResultKind::CellField, map_test_cache::PathOf(kTenth)}}),
            firstMap, GridFile(kTenth, 1, 1, {0})};
        std::ranges::copy(ground, std::back_inserter(files));
        const auto mounted =
            cache->Mount(std::make_unique<gated_source::GatedSource>(std::move(files), held, gate), 1);
        REQUIRE(mounted.has_value());
        ClientSession session(std::move(parts), recording ? &*recording : nullptr, log);
        app = map_shell::Require(MapApp::Create(options, std::move(cache), std::move(session), log));
        if (ground.empty()) {
            app->Tools().Shell().BringToFront("Map");
        }
    }

    // Opens the tool with a server in memory, and gives it.
    ServerInMemory& OpenWithServer(std::string_view held = {}) {
        OnlineParts parts;
        auto server = std::make_unique<ServerInMemory>();
        ServerInMemory& given = *server;
        parts.server = std::move(server);
        parts.client = std::make_unique<mu::online::OnlineClient>(*parts.server, log, std::nullopt);
        client = parts.client.get();
        Open(std::move(parts), held);
        return given;
    }

    // Opens the tool with the parts that MuClient makes from the options, with the recording and the replay,
    // over this transport.
    void OpenAsMuClient(std::unique_ptr<mu::online::Transport> transport, std::string_view held = {}) {
        recording.emplace(map_shell::Require(RecordingTools::Prepare(options, log)));
        std::optional<mu::session::SessionOptions> session;
        if (options.Online()) {
            session = SessionOptionsOf(options);
        }
        OnlineParts parts =
            mu::app::MakeOnlineParts(options, std::move(session), std::move(transport), &*recording, log);
        client = parts.client.get();
        Open(std::move(parts), held);
    }

    // Frames until `done`, all of which leave the program open.
    void FramesUntil(const std::function<bool()>& done) {
        const nexum::time::MonotonicClock clock;
        while (!done() && clock.Elapsed() < viewer_setup::kPatience) {
            REQUIRE(app->Iterate() == AppStatus::Continue);
        }
        REQUIRE(done());
    }

    void Frames(int count) {
        for (int frame = 0; frame < count; ++frame) {
            REQUIRE(app->Iterate() == AppStatus::Continue);
        }
    }

    // A frame with exactly one tick.
    void FrameWithATick() {
        now += 0.04;
        REQUIRE(app->Frame(Seconds{now}, Seconds{nexum::time::kTickDuration}, DrawsNothing()) ==
                AppStatus::Continue);
    }

    // Opens this line of the list of the maps, with a click on it.
    void OpenFromTheList(std::size_t line) {
        const auto place = app->Tools().Maps().LineMiddle(line);
        REQUIRE(place.has_value());
        for (const EventKind kind :
             {EventKind::PointerMoved, EventKind::MouseButtonPressed, EventKind::MouseButtonReleased}) {
            platform::Event event;
            event.kind = kind;
            event.window = app->Window().PlatformWindow().Id();
            event.pointer = *place;
            event.button = platform::MouseButton::Left;
            REQUIRE(app->OnEvent(event) == AppStatus::Continue);
            Frames(1);
        }
    }

    // Clicks on a place of the window with the right button, in frames in which no time goes by, so without a
    // tick.
    void RightClick(Vec2 place) {
        for (const EventKind kind :
             {EventKind::PointerMoved, EventKind::MouseButtonPressed, EventKind::MouseButtonReleased}) {
            platform::Event event = viewer_shell::ButtonAt(kind, place, platform::MouseButton::Right);
            event.window = app->Window().PlatformWindow().Id();
            REQUIRE(app->OnEvent(event) == AppStatus::Continue);
            REQUIRE(app->Frame(Seconds{now}, Seconds{0.0}, DrawsNothing()) == AppStatus::Continue);
        }
    }

    // The cell of the character in its walk, ahead of the server.
    [[nodiscard]] GridCell CellOfWalk() const {
        REQUIRE(client->WalkOfHero() != nullptr);
        return client->WalkOfHero()->Walk().Cell();
    }

    // Frames until the program ends by itself, and its answer.
    [[nodiscard]] AppStatus FramesUntilTheEnd() {
        const nexum::time::MonotonicClock clock;
        AppStatus status = AppStatus::Continue;
        while (status == AppStatus::Continue && clock.Elapsed() < viewer_setup::kPatience) {
            status = app->Iterate();
        }
        return status;
    }

    void WaitForTheMap(AttributeGridNumbers map) {
        FramesUntil([&] {
            const mu::maptool::AskedMap* const shown = app->Tools().ShownMap();
            return shown != nullptr && shown->numbers == map;
        });
    }

    // Frames until the panels show this text, which a tick after the map may bring.
    void WaitForTheText(std::string_view text) {
        FramesUntil([&] { return Shows(ShownText(), text); });
    }

    // Closes the program, as the system asks for it.
    [[nodiscard]] AppStatus Close() {
        platform::Event quit;
        quit.kind = EventKind::QuitRequested;
        return app->OnEvent(quit);
    }

    [[nodiscard]] std::string ShownText() {
        return viewer_shell::TextShownBy(app->Tools().Shell(), map_shell::kTargetOfAllPanels);
    }

    [[nodiscard]] std::size_t CountOfLog(std::string_view message) const {
        return static_cast<std::size_t>(std::ranges::count_if(
            sink.Entries(), [message](const auto& entry) { return entry.message == message; }));
    }
    [[nodiscard]] bool LogHas(std::string_view message) const { return CountOfLog(message) > 0; }

    // The lines of the end of the session in the log.
    [[nodiscard]] Lines Summaries() const {
        Lines lines;
        for (const auto& entry : sink.Entries()) {
            if (entry.message.starts_with("the session ends: ")) {
                lines.push_back(entry.message);
            }
        }
        return lines;
    }

    // The lines of the summary of the times of all the frames in the log.
    [[nodiscard]] Lines RunSummaries() const {
        Lines lines;
        for (const auto& entry : sink.Entries()) {
            if (entry.category == "time" && entry.message.starts_with("the whole run: ")) {
                lines.push_back(entry.message);
            }
        }
        return lines;
    }

    // Whether a text is in a line of the log, such as the password, which never is.
    [[nodiscard]] bool LogMentions(std::string_view text) const {
        return std::ranges::any_of(sink.Entries(), [text](const auto& entry) {
            return entry.message.find(text) != std::string::npos;
        });
    }
};

// The character on a map of the server, in view.
void EnterWorld(ServerInMemory& server, std::uint16_t map) {
    mu::world::HeroLoaded hero = world_events::Hero();
    hero.map = map;
    server.given = {hero, world_events::Player(kHero, "test0Dk", {145, 123}),
                    world_events::Monster(kMonster, 14, {140, 123})};
    server.state = ServerState::InWorld;
}

// An open map as large as the ones of the game.
[[nodiscard]] map_test_cache::CacheFile OpenField() {
    return GridFile(kFirst, 256, 256, std::vector<std::uint8_t>(std::size_t{256} * 256));
}

// The live server of MuClient over a transport in memory, with the recorder of --record.
struct LiveTool {
    ToolOfTest tool;
    // The tool owns it.
    test_transport::ScriptedTransport* transport = nullptr;

    explicit LiveTool(std::string_view name, std::optional<std::uint32_t> worldSeconds = std::nullopt,
                      std::optional<map_test_cache::CacheFile> firstMap = std::nullopt,
                      std::vector<GridCell> walkPoints = {},
                      std::vector<map_test_cache::CacheFile> ground = {})
        : tool(name) {
        tool.options.walkPoints = std::move(walkPoints);
        tool.ground = std::move(ground);
        if (firstMap) {
            tool.firstMap = *std::move(firstMap);
        }
        tool.options.worldSeconds = worldSeconds;
        tool.options.connectServer = mu::app::ServerAddress{.host = "127.0.0.1", .port = 44406};
        tool.options.account = std::string(kAccount);
        tool.options.recordPath = (tool.folder / "live.mucap").string();
        tool.options.serverVersion = "OpenMU of the test";
        auto made = std::make_unique<test_transport::ScriptedTransport>();
        transport = made.get();
        tool.OpenAsMuClient(std::move(made));
    }

    // The answers of the server up to the one of the login, one for each frame.
    void WalkToTheLogin(std::uint8_t result) {
        using namespace session_messages;
        transport->Connected();
        for (const Bytes& answer : {Hello(), ServerList(), ConnectionInfo()}) {
            Answer(answer);
        }
        transport->Connected();
        Answer(GameServerEntered());
        Answer(LoginResponse(result));
    }

    // On to the world, with the character and an NPC in view, on the map 0.
    void WalkToTheWorld() {
        using namespace session_messages;
        WalkToTheLogin(1);
        for (const Bytes& answer :
             {CharacterList({"test0Dk"}), CharacterInformation(), HeroEntered(), NpcCameIntoView()}) {
            Answer(answer);
        }
    }

    void Answer(const session_messages::Bytes& message) {
        transport->Message(message);
        tool.Frames(1);
    }

    // The requests to walk (C1, the length and D4) that the session sent, without the pings, which leave by
    // the clock and so in any frame.
    [[nodiscard]] std::vector<session_messages::Bytes> RequestsToWalk() const {
        std::vector<session_messages::Bytes> requests;
        std::ranges::copy_if(transport->sent, std::back_inserter(requests), [](const auto& message) {
            return message.size() > 2 && message[2] == std::byte{0xD4};
        });
        return requests;
    }

    [[nodiscard]] mu::recording::Recording ReadRecording() const {
        return map_shell::Require(
            mu::recording::ReadRecording(std::filesystem::path(*tool.options.recordPath)));
    }
};

// How long a recording is, from the entry in the world to its end.
[[nodiscard]] Seconds LengthOf(const mu::recording::Recording& recording) {
    std::uint64_t microseconds = 0;
    for (auto cursor = recording.Records(); !cursor.AtEnd();) {
        const mu::recording::Record record = cursor.Next();
        if (const auto* const end = std::get_if<mu::recording::RecordingEnd>(&record)) {
            microseconds = end->time;
        }
    }
    return Seconds{static_cast<double>(microseconds) / 1.0e6};
}

// Whether the bytes of a file have this text.
[[nodiscard]] bool FileHas(const std::filesystem::path& file, std::string_view text) {
    const std::vector<std::byte> bytes =
        map_shell::Require(platform::ReadFileBytes(file, std::size_t{1024} * 1024));
    const auto same = [](std::byte byte, char letter) { return byte == static_cast<std::byte>(letter); };
    return !std::ranges::search(bytes, text, same).empty();
}

} // namespace

TEST_CASE(
    "[0008-CA-15] each frame of the map tool draws the panels, takes the events of the session, runs its "
    "clocks and applies the events only in a tick") {
    ToolOfTest tool("steps");
    ServerInMemory& server = tool.OpenWithServer();
    // The server starts with the program, before the first frame.
    CHECK(server.steps == Lines{"start"});
    CHECK(tool.CountOfLog("the map tool opened with a session") == 1);
    const auto asked = [&tool] { return tool.app->Tools().Opening().Asked().state; };
    server.steps.clear();
    EnterWorld(server, 0);

    // An event for each frame, for some ticks: the frames of a fast screen are more than the ticks.
    const Lines without{"take", "clock"};
    const Lines with{"take", "clock", "applied"};
    std::size_t ticks = 0;
    const nexum::time::MonotonicClock clock;
    while (clock.Elapsed() < Seconds{0.6} || (ticks < 2 && clock.Elapsed() < viewer_setup::kPatience)) {
        tool.Frames(1);
        // The network, the clocks and then the ticks of this same frame.
        const Lines steps = std::exchange(server.steps, {});
        const bool ticked = steps == with;
        CHECK((ticked || steps == without));
        ticks += ticked ? 1 : 0;
        // The panels were drawn before the first tick with the character, so its map opens in the next frame.
        if (ticks == 1 && ticked) {
            CHECK(asked() == mu::maptool::AskedMapState::None);
            tool.Frames(1);
            CHECK(asked() != mu::maptool::AskedMapState::None);
            server.steps.clear();
        }
        server.given.emplace_back(mu::world::HeroStatsChanged{});
    }
    REQUIRE(ticks > 1);
    // Every tick empties the queue. Beyond the ticks of the time that passed, there are the one that the
    // first frame owed to the start of the program and the one that was already near.
    CHECK(static_cast<double>(ticks) <= (clock.Elapsed() / Seconds{nexum::time::kTickDuration}) + 2.0);
}

TEST_CASE("[0008-CA-15] the map tool shows the map of the character, the next one it goes to, and, when the "
          "session falls, stays open with the reason and ends with an error") {
    ToolOfTest tool("falls");
    ServerInMemory& server = tool.OpenWithServer();
    tool.Frames(1);
    CHECK(Shows(tool.ShownText(), "Sessão: entrando no mundo..."));

    EnterWorld(server, 0);
    tool.WaitForTheMap(kFirst);
    std::string shown = tool.ShownText();
    CHECK(Shows(shown, "Sessão: no mundo"));
    CHECK(Shows(shown, "test0Dk (145, 123)"));
    CHECK(Shows(shown, "1 objeto em volta"));

    // The map 9 of the server is in the folder 10.
    EnterWorld(server, 9);
    tool.WaitForTheMap(kTenth);

    // An event that comes with the fall still reaches the world.
    server.given = {mu::world::ObjectLeft{.id = kMonster}};
    server.state = ServerState::Failed;
    server.reason = "the server of the test went away";
    tool.FramesUntil([&] { return tool.LogHas(kStaysOpen); });
    const Lines summaries = tool.Summaries();
    REQUIRE(summaries.size() == 1);
    CHECK(summaries.front().ends_with(" s in the world, a server in memory, objects in view: 1"));

    // The session is over: the frames go on without it, and the panels keep what it left.
    const std::size_t steps = server.steps.size();
    tool.Frames(5);
    CHECK(server.steps.size() == steps);
    CHECK(tool.app->Tools().ShownMap()->numbers == kTenth);
    shown = tool.ShownText();
    CHECK(Shows(shown, "Sessão: falhou: the server of the test went away"));
    CHECK(Shows(shown, "test0Dk (145, 123)"));
    CHECK(Shows(shown, "0 objetos em volta"));

    CHECK(tool.Close() == AppStatus::Failure);
    CHECK(tool.CountOfLog(kStaysOpen) == 1);
    CHECK(tool.Summaries() == summaries);
}

TEST_CASE("[0008-CA-15] a server that ends without a failure leaves the map tool open, and the tool closes "
          "with success") {
    ToolOfTest tool("ends");
    ServerInMemory& server = tool.OpenWithServer();
    EnterWorld(server, 0);
    tool.WaitForTheMap(kFirst);
    server.state = ServerState::Ended;
    tool.FramesUntil([&] { return tool.LogHas(kStaysOpen); });
    tool.Frames(3);
    CHECK(tool.CountOfLog("the server ended the session") == 1);
    const std::string shown = tool.ShownText();
    CHECK(Shows(shown, "Sessão: terminou"));
    CHECK(Shows(shown, "1 objeto em volta"));
    CHECK(tool.Close() == AppStatus::Success);
    CHECK(tool.Summaries().size() == 1);
}

TEST_CASE("[0009-CA-04] a session that fails, whenever it does, ends the map tool with an error") {
    ToolOfTest tool("fails_at_the_end");
    ServerInMemory& server = tool.OpenWithServer();
    // The time of the frames is of the test: a frame that takes no time has no tick.
    const auto frameWithoutATick = [&tool] {
        return tool.app->Frame(Seconds{1.0}, Seconds{0.0}, DrawsNothing());
    };
    std::string_view summary = "a server in memory, objects in view: 2";
    SUBCASE("in the end of a session that the server ended, with the window open for longer") {
        // The server ends with events that wait for a tick: the end applies them, and only they bring the
        // failure. The window stays open, and still answers with it when it closes.
        EnterWorld(server, 0);
        server.failsInTheNextTick = true;
        REQUIRE(frameWithoutATick() == AppStatus::Continue);
        CHECK(server.applied == 0);
        server.state = ServerState::Ended;
        REQUIRE(frameWithoutATick() == AppStatus::Continue);
        CHECK(tool.CountOfLog("the server ended the session") == 1);
        CHECK(tool.CountOfLog(kStaysOpen) == 1);
        CHECK(server.applied == 3);
        tool.Frames(3);
        CHECK(Shows(tool.ShownText(), "Sessão: falhou: the tick of the test failed"));
    }
    SUBCASE("in the end that the window asked for") {
        EnterWorld(server, 0);
        server.failsInTheNextTick = true;
        REQUIRE(frameWithoutATick() == AppStatus::Continue);
        CHECK(server.applied == 0);
    }
    SUBCASE("before the first frame, with nothing waiting for a tick") {
        server.state = ServerState::Failed;
        summary = "never in the world, a server in memory";
    }
    CHECK(tool.Close() == AppStatus::Failure);
    const Lines summaries = tool.Summaries();
    REQUIRE(summaries.size() == 1);
    CHECK_MESSAGE(summaries.front().ends_with(summary), summaries.front());
    // Whoever asks again gets the same answer.
    CHECK(tool.Close() == AppStatus::Failure);
    CHECK(tool.Summaries().size() == 1);
}

TEST_CASE("[0008-CA-15] with --frames or --world-seconds, the end of the session ends the map tool, with the "
          "exit code of the session") {
    ToolOfTest tool("ends_by_itself");
    SUBCASE("a session that falls, with --frames") {
        tool.options.frameLimit = kManyFrames;
        ServerInMemory& server = tool.OpenWithServer();
        tool.Frames(2);
        server.state = ServerState::Failed;
        CHECK(tool.FramesUntilTheEnd() == AppStatus::Failure);
        CHECK(tool.Summaries() == Lines{"the session ends: never in the world, a server in memory"});
    }
    SUBCASE("a server that ends, with --frames") {
        tool.options.frameLimit = kManyFrames;
        ServerInMemory& server = tool.OpenWithServer();
        EnterWorld(server, 0);
        tool.Frames(2);
        server.state = ServerState::Ended;
        CHECK(tool.FramesUntilTheEnd() == AppStatus::Success);
    }
    SUBCASE("a session that falls, with --world-seconds") {
        tool.options.worldSeconds = 3600;
        ServerInMemory& server = tool.OpenWithServer();
        tool.Frames(2);
        server.state = ServerState::Failed;
        CHECK(tool.FramesUntilTheEnd() == AppStatus::Failure);
    }
    SUBCASE("the frames of --frames, with the session still there") {
        tool.options.frameLimit = 3;
        static_cast<void>(tool.OpenWithServer());
        CHECK(tool.FramesUntilTheEnd() == AppStatus::Success);
        CHECK(tool.LogHas("drew 3 frames, as --frames asked"));
    }
    CHECK_FALSE(tool.LogHas(kStaysOpen));
    CHECK(tool.Summaries().size() == 1);
}

TEST_CASE("[0008-CA-15] the map tool stays in the world as long as --world-seconds asks, records it and ends "
          "with success") {
    LiveTool live("world_seconds", 1);
    ToolOfTest& tool = live.tool;
    live.WalkToTheWorld();
    CHECK(tool.FramesUntilTheEnd() == AppStatus::Success);
    CHECK(tool.LogHas("stayed in the world as long as --world-seconds asked"));
    const Lines summaries = tool.Summaries();
    REQUIRE(summaries.size() == 1);
    CHECK(summaries.front().ends_with(" s in the world, pings sent: 0, objects in view: 2"));
    CHECK_FALSE(tool.LogHas(kStaysOpen));
    tool.app.reset();
    CHECK(tool.recording->WriteRecording(0) == 0);
    const mu::recording::Recording recorded = live.ReadRecording();
    CHECK(recorded.End() == mu::recording::EndReason::Closed);
    CHECK(recorded.Messages() == 3);
    CHECK(LengthOf(recorded) >= Seconds{1.0});
}

TEST_CASE("[0008-CA-15] the map tool writes the ticks and the times of the frames to the log every 5 "
          "seconds, with a session and after its end") {
    ToolOfTest tool("reports");
    ServerInMemory& server = tool.OpenWithServer();
    EnterWorld(server, 0);
    // 11 seconds of frames of 40 ms, one tick each, at the times of the test. The session ends in the
    // middle.
    const MapApp::FrameDrawing nothing = DrawsNothing();
    for (int frame = 1; frame <= 275; ++frame) {
        if (frame == 200) {
            server.state = ServerState::Ended;
        }
        REQUIRE(tool.app->Frame(Seconds{0.04 * frame}, Seconds{0.04}, nothing) == AppStatus::Continue);
    }
    CHECK(tool.LogHas(kStaysOpen));
    Lines reports;
    for (const auto& entry : tool.sink.Entries()) {
        if (entry.category == "time") {
            CHECK(entry.level == nexum::debug::LogLevel::Info);
            reports.push_back(entry.message);
        }
    }
    REQUIRE(reports.size() == 2);
    for (const std::string& report : reports) {
        CAPTURE(report);
        CHECK(report.starts_with("25.0 ticks per second, 0.00 ticks dropped, "));
        CHECK(Shows(report, " frames, mean frame 40.0 ms, worst 1% 40.0 ms, longest frame 40.0 ms, "));
    }
}

TEST_CASE("[0009-CA-05] the map tool that stays open after its session writes the summary of all its frames "
          "once, when it closes") {
    ToolOfTest tool("run_summary");
    ServerInMemory& server = tool.OpenWithServer();
    EnterWorld(server, 0);
    // 130 frames of 40 ms, one tick each, and one of 250 ms, whose 50 ms above 5 ticks are dropped: a report
    // after 5 seconds, and a piece without one. The session falls in the first report.
    const MapApp::FrameDrawing nothing = DrawsNothing();
    for (int frame = 1; frame <= 130; ++frame) {
        if (frame == 100) {
            server.state = ServerState::Failed;
        }
        REQUIRE(tool.app->Frame(Seconds{0.04 * frame}, Seconds{0.04}, nothing) == AppStatus::Continue);
    }
    REQUIRE(tool.app->Frame(Seconds{5.45}, Seconds{0.25}, nothing) == AppStatus::Continue);
    CHECK(tool.LogHas(kStaysOpen));
    CHECK(tool.Close() == AppStatus::Failure);
    // The end of the session and the answer to the close write nothing: the program is still there.
    CHECK(tool.RunSummaries().empty());
    tool.app.reset();
    CHECK(tool.RunSummaries() ==
          Lines{"the whole run: 131 frames, mean frame 41.6 ms, worst 1% of the reports from 40.0 to "
                "250.0 ms, longest frame 250.0 ms, 1.25 ticks dropped"});
}

TEST_CASE("[0009-CA-05] the map tool writes the summary of its frames once, however it ends") {
    ToolOfTest tool("run_summary_ends");
    AppStatus expected = AppStatus::Success;
    AppStatus ended = AppStatus::Continue;
    std::string frames = "3 frames, ";
    const auto close = [&tool](EventKind kind) {
        platform::Event event;
        event.window = tool.app->Window().PlatformWindow().Id();
        event.kind = kind;
        event.key = platform::Key::Escape;
        return tool.app->OnEvent(event);
    };
    SUBCASE("with Esc, without a session") {
        tool.Open({});
        tool.Frames(3);
        ended = close(EventKind::KeyPressed);
    }
    SUBCASE("with the button of the window") {
        static_cast<void>(tool.OpenWithServer());
        tool.Frames(3);
        ended = close(EventKind::WindowCloseRequested);
    }
    SUBCASE("by the system, before the first frame") {
        static_cast<void>(tool.OpenWithServer());
        frames = "no frames";
        ended = close(EventKind::QuitRequested);
    }
    SUBCASE("by --frames") {
        tool.options.frameLimit = 3;
        static_cast<void>(tool.OpenWithServer());
        ended = tool.FramesUntilTheEnd();
    }
    SUBCASE("by a session that falls") {
        tool.options.frameLimit = kManyFrames;
        ServerInMemory& server = tool.OpenWithServer();
        tool.Frames(2);
        server.state = ServerState::Failed;
        expected = AppStatus::Failure;
        ended = tool.FramesUntilTheEnd();
    }
    SUBCASE("by a replay stopped before its end") {
        tool.options.replayPath = NEXUM_REFERENCE_RECORDING;
        tool.options.frameLimit = 3;
        tool.OpenAsMuClient(nullptr);
        expected = AppStatus::Failure;
        ended = tool.FramesUntilTheEnd();
    }
    CHECK(ended == expected);
    CHECK(tool.RunSummaries().empty());
    tool.app.reset();
    const Lines summaries = tool.RunSummaries();
    REQUIRE(summaries.size() == 1);
    CHECK_MESSAGE(summaries.front().starts_with("the whole run: " + frames), summaries.front());
    // The work of the processor on the frames after the one that showed the window (slice 10).
    const Lines work = processor_line::LinesIn(tool.sink);
    REQUIRE(work.size() == 1);
    CHECK_MESSAGE(work.front().starts_with(processor_line::StartOf(frames == "no frames" ? 0 : 3)),
                  work.front());
}

TEST_CASE(
    "[0010-CA-24] the work of the processor on the frames of the map tool counts from the start of each "
    "one") {
    ToolOfTest tool("processor_times");
    tool.Open({});
    constexpr int kFrames = 10;
    Seconds framesTook{0.0};
    for (int frame = 0; frame < kFrames; ++frame) {
        const nexum::time::MonotonicClock clock;
        REQUIRE(tool.app->Iterate() == AppStatus::Continue);
        framesTook += frame > 0 ? clock.Elapsed() : Seconds{0.0};
    }
    tool.app.reset();
    const Lines work = processor_line::LinesIn(tool.sink);
    REQUIRE(work.size() == 1);
    CHECK_MESSAGE(work.front().starts_with(processor_line::StartOf(kFrames)), work.front());
    processor_line::CheckWorkIsWithin(work.front(), kFrames, framesTook);
}

TEST_CASE("[0008-CA-15] closing the map tool ends the session that runs, with its summary and success") {
    ToolOfTest tool("closes");
    ServerInMemory& server = tool.OpenWithServer();
    EnterWorld(server, 0);
    tool.WaitForTheMap(kFirst);
    // A third object, which comes in a frame that took no time and so has no tick: no tick took it yet, and
    // the end still applies it.
    const std::size_t applied = server.applied;
    server.given = {world_events::Monster({0x1000}, 14, {140, 124})};
    REQUIRE(tool.app->Frame(Seconds{0.0}, Seconds{0.0}, DrawsNothing()) == AppStatus::Continue);
    REQUIRE(server.given.empty());
    REQUIRE(server.applied == applied);
    platform::Event event;
    event.window = tool.app->Window().PlatformWindow().Id();
    SUBCASE("with Esc") {
        event.kind = EventKind::KeyPressed;
        event.key = platform::Key::Escape;
    }
    SUBCASE("with the button of the window") {
        event.kind = EventKind::WindowCloseRequested;
    }
    SUBCASE("by the system") {
        event.kind = EventKind::QuitRequested;
    }
    CHECK(tool.app->OnEvent(event) == AppStatus::Success);
    const Lines summaries = tool.Summaries();
    REQUIRE(summaries.size() == 1);
    CHECK(summaries.front().ends_with(" s in the world, a server in memory, objects in view: 3"));
}

TEST_CASE("[0008-CA-15] a live session is recorded in the map tool, with the pieces of --record, and its "
          "recording is replayed in it") {
    LiveTool live("recorded");
    ToolOfTest& tool = live.tool;
    const nexum::time::MonotonicClock clock;
    live.WalkToTheWorld();
    const Seconds walked = clock.Elapsed();
    tool.WaitForTheMap(kFirst);
    tool.WaitForTheText("1 objeto em volta");
    std::string shown = tool.ShownText();
    CHECK(Shows(shown, "Sessão: no mundo"));
    CHECK(Shows(shown, "test0Dk (145, 123)"));

    // The NPC leaves right before the connection falls: the recording has it too.
    live.Answer(session_messages::NpcLeftTheView());
    live.transport->Closed("the server went away");
    tool.FramesUntil([&] { return tool.LogHas(kStaysOpen); });
    shown = tool.ShownText();
    CHECK(Shows(shown, "Sessão: falhou: the connection to the Game Server"));
    CHECK(Shows(shown, "closed: the server went away"));
    // The window stays open after the session for longer than it took to get to the world, where the
    // recording starts, and the recording does not count that time.
    const Seconds over = clock.Elapsed();
    std::this_thread::sleep_for(walked + std::chrono::milliseconds(200));
    tool.Frames(2);
    CHECK(tool.Close() == AppStatus::Failure);
    tool.app.reset();
    CHECK(tool.recording->WriteRecording(1) == 1);

    const mu::recording::Recording recorded = live.ReadRecording();
    CHECK(recorded.Header().server == "OpenMU of the test");
    CHECK(recorded.End() == mu::recording::EndReason::SessionFailed);
    CHECK(LengthOf(recorded) <= over);
    CHECK(recorded.Messages() == 4);
    CHECK(recorded.Ticks() >= 1);
    CHECK(recorded.Checkpoints() >= 1);
    // The account and the password reach neither the file nor the log (INV-18).
    for (const std::string_view secret : {kAccount, kPassword}) {
        CAPTURE(secret);
        CHECK_FALSE(FileHas(*tool.options.recordPath, secret));
        CHECK_FALSE(tool.LogMentions(secret));
    }

    // The same session without the server.
    ToolOfTest again("replayed");
    again.options.replayPath = tool.options.recordPath;
    again.OpenAsMuClient(nullptr);
    again.FramesUntil([&] { return again.LogHas(kStaysOpen); });
    CHECK(again.LogHas("the replay reached the end of the recording, where the session failed: every tick "
                       "and checkpoint matched"));
    again.WaitForTheMap(kFirst);
    shown = again.ShownText();
    CHECK(Shows(shown, "Sessão: terminou"));
    CHECK(Shows(shown, "0 objetos em volta"));
    CHECK(again.Close() == AppStatus::Success);
    const Lines summaries = again.Summaries();
    REQUIRE(summaries.size() == 1);
    CHECK(summaries.front().find("the replay checked 4 messages, 0 commands, " +
                                 std::to_string(recorded.Ticks()) + " tick") != std::string::npos);
}

TEST_CASE("[0008-CA-15] a login that the server refuses leaves the map tool open with the reason, and never "
          "shows the password") {
    LiveTool live("refused");
    ToolOfTest& tool = live.tool;
    live.WalkToTheLogin(0);
    tool.FramesUntil([&] { return tool.LogHas(kStaysOpen); });
    // The panels show the reason in the frame after the one in which it came.
    tool.Frames(1);
    const std::string shown = tool.ShownText();
    CHECK(Shows(shown, "Sessão: falhou: "));
    CHECK(Shows(shown, "invalid password"));
    CHECK_FALSE(Shows(shown, kPassword));
    CHECK_FALSE(tool.LogMentions(kPassword));
    CHECK(tool.Summaries() == Lines{"the session ends: never in the world, pings sent: 0"});
    CHECK(tool.Close() == AppStatus::Failure);
    tool.app.reset();
    CHECK(tool.recording->WriteRecording(1) == 1);
    const mu::recording::Recording recorded = live.ReadRecording();
    CHECK(recorded.End() == mu::recording::EndReason::SessionFailed);
    CHECK(recorded.Messages() == 0);
}

TEST_CASE("[0008-CA-15] a replay in the map tool that is closed before its end, or that differs from its "
          "recording, ends with an error, as without the tool") {
    ToolOfTest tool("replays");
    SUBCASE("closed before its end") {
        tool.options.replayPath = NEXUM_REFERENCE_RECORDING;
        tool.OpenAsMuClient(nullptr);
        tool.WaitForTheMap(kFirst);
        CHECK(Shows(tool.ShownText(), "Sessão: no mundo"));
        CHECK(tool.Close() == AppStatus::Failure);
        CHECK(tool.CountOfLog(kStoppedReplay) == 1);
        CHECK_FALSE(tool.LogHas(kStaysOpen));
    }
    SUBCASE("stopped by --frames") {
        tool.options.replayPath = NEXUM_REFERENCE_RECORDING;
        tool.options.frameLimit = 2;
        tool.OpenAsMuClient(nullptr);
        CHECK(tool.FramesUntilTheEnd() == AppStatus::Failure);
        CHECK(tool.CountOfLog(kStoppedReplay) == 1);
    }
    SUBCASE("with a difference") {
        tool.options.replayPath = recording_seeds::PathOf("tick-difference.bin");
        tool.OpenAsMuClient(nullptr);
        tool.FramesUntil([&] { return tool.LogHas(kStaysOpen); });
        tool.Frames(1);
        CHECK(Shows(tool.ShownText(), "Sessão: falhou: the tick 2 at 340000 us took "));
        CHECK(tool.Close() == AppStatus::Failure);
        CHECK_FALSE(tool.LogHas(kStoppedReplay));
    }
    CHECK(tool.Summaries().size() == 1);
}

TEST_CASE("[0008-CA-15] the map tool closes with the connection and a reading of the cache pending, and "
          "leaves neither behind") {
    auto server = map_shell::Require(nexum::net::LoopbackServer::Start());
    ToolOfTest tool("pending");
    tool.options.connectServer = mu::app::ServerAddress{.host = "127.0.0.1", .port = server->Port()};
    tool.options.account = std::string(kAccount);
    tool.OpenAsMuClient(std::make_unique<mu::online::NetworkTransport>(), nexum::assets::kCacheIndexName);
    REQUIRE(server->Accept(10.0).has_value());
    // The server never answers, and the worker holds the index: the frames wait for neither (INV-06).
    tool.FramesUntil([&] { return tool.gate.started.load(); });
    tool.Frames(3);
    CHECK(Shows(tool.ShownText(), "Sessão: entrando no mundo..."));
    CHECK(tool.Close() == AppStatus::Success);
    std::thread opener([&tool] {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        tool.gate.open = true;
    });
    tool.app.reset();
    opener.join();
    CHECK(server->WaitForClientToClose(10.0));
    CHECK(tool.Summaries() == Lines{"the session ends: never in the world, pings sent: 0"});
    CHECK_FALSE(tool.LogMentions(kPassword));
    CHECK(std::ranges::none_of(
        tool.sink.Entries(), [](const auto& entry) { return entry.level == nexum::debug::LogLevel::Error; }));
}

namespace {

// The map tool with the character at (145, 123) on an open map as large as the ones of the game, and its
// server.
struct WalkingTool {
    ToolOfTest tool;
    ServerInMemory* server = nullptr;

    // `held` is the file of the cache whose reading waits for the gate, and `walkPoints`, the points of
    // --walk.
    explicit WalkingTool(std::string_view name, std::string_view held = {},
                         std::vector<GridCell> walkPoints = {})
        : tool(name) {
        tool.options.walkPoints = std::move(walkPoints);
        tool.firstMap = OpenField();
        server = &tool.OpenWithServer(held);
        EnterWorld(*server, 0);
        tool.FramesUntil([this] { return tool.client->WalkOfHero() != nullptr; });
        REQUIRE(tool.CellOfWalk() == GridCell{.x = 145, .y = 123});
    }

    // The directions of the only command that left since the last call.
    [[nodiscard]] std::vector<int> TakeWalk() {
        const auto walks = std::exchange(server->walks, {});
        REQUIRE(walks.size() == 1);
        return {walks.front().Directions().begin(), walks.front().Directions().end()};
    }
};

} // namespace

TEST_CASE(
    "[0009-CA-12] the map tool gives the client the map of the character once it is open, and the one of "
    "another map that opens later does not take its place") {
    const std::string firstMap = map_test_cache::PathOf(kFirst);
    WalkingTool walking("walks", firstMap);
    ToolOfTest& tool = walking.tool;
    // The worker holds the map, and no order is taken without it.
    tool.FramesUntil([&] { return tool.gate.started.load(); });
    tool.Frames(2);
    CHECK(tool.client->NeedsMapOfHero());
    CHECK(tool.client->OrderWalk({.x = 144, .y = 126}) == OrderOutcome::NoMap);
    tool.gate.open = true;
    tool.WaitForTheMap(kFirst);
    CHECK_FALSE(tool.client->NeedsMapOfHero());

    // An order leaves in the next tick, and only then.
    REQUIRE(tool.client->OrderWalk({.x = 144, .y = 126}) == OrderOutcome::Taken);
    CHECK(walking.server->walks.empty());
    tool.FrameWithATick();
    CHECK(walking.TakeWalk() == std::vector<int>{6, 5, 5});

    // The map of one cell opens in the tool, and the character still walks on its own map.
    tool.OpenFromTheList(1);
    tool.WaitForTheMap(kTenth);
    CHECK_FALSE(tool.client->NeedsMapOfHero());
    const GridCell cell = tool.CellOfWalk();
    REQUIRE(tool.client->OrderWalk({.x = cell.x + 3, .y = cell.y}) == OrderOutcome::Taken);
    // At the latest, in the second half of the step that the character is on.
    for (int tick = 0; tick < 7 && walking.server->walks.empty(); ++tick) {
        tool.FrameWithATick();
    }
    CHECK(walking.TakeWalk() == std::vector<int>{3, 3, 3});
}

TEST_CASE(
    "[0009-CA-10] the session that ends in the middle of a walk leaves the character on its cell in the "
    "map tool that stays open") {
    WalkingTool walking("walk_ends");
    ToolOfTest& tool = walking.tool;
    ServerState ended = ServerState::Failed;
    AppStatus answer = AppStatus::Failure;
    SUBCASE("because it falls") {}
    SUBCASE("because the server ends it") {
        ended = ServerState::Ended;
        answer = AppStatus::Success;
    }
    tool.WaitForTheMap(kFirst);
    REQUIRE(tool.client->OrderWalk({.x = 145, .y = 130}) == OrderOutcome::Taken);
    for (int tick = 0; tick < 10; ++tick) {
        tool.FrameWithATick();
    }
    CHECK(walking.TakeWalk() == std::vector<int>{5, 5, 5, 5, 5, 5, 5});
    const GridCell cell{.x = 145, .y = 125};
    REQUIRE(tool.CellOfWalk() == cell);
    walking.server->state = ended;
    tool.FrameWithATick();
    CHECK(tool.CountOfLog(kStaysOpen) == 1);
    // The step that began in the tick 9 ends in the tick 17, after the end of the session.
    const std::size_t steps = walking.server->steps.size();
    for (int tick = 12; tick <= 40; ++tick) {
        tool.FrameWithATick();
        CAPTURE(tick);
        CHECK(tool.CellOfWalk() == cell);
        CHECK(tool.client->WalkOfHero()->Walk().IsWalking() == (tick < 17));
    }
    CHECK(tool.client->OrderWalk({.x = 145, .y = 130}) == OrderOutcome::NotInWorld);
    tool.FrameWithATick();
    // Nothing of it reached the server.
    CHECK(walking.server->steps.size() == steps);
    CHECK(tool.Close() == answer);
}

TEST_CASE("[0009-CA-12] [0009-CA-13] the character of a replay in the map tool walks the walk that the file "
          "of the recording has") {
    constexpr GridCell kEnd{.x = 144, .y = 126};
    LiveTool live("walk_recorded", std::nullopt, OpenField());
    ToolOfTest& tool = live.tool;
    live.WalkToTheWorld();
    tool.WaitForTheMap(kFirst);
    REQUIRE(tool.client->OrderWalk(kEnd) == OrderOutcome::Taken);
    // From here on, a tick for each frame: the order leaves, the server answers it and the walk ends.
    tool.FrameWithATick();
    live.transport->Message(session_messages::HeroWalked());
    for (int tick = 0; tick < 60; ++tick) {
        tool.FrameWithATick();
    }
    CHECK(tool.CellOfWalk() == kEnd);
    // The last message keeps the time of the test in the recording: closing the window has another clock.
    live.transport->Message(session_messages::NpcLeftTheView());
    tool.FrameWithATick();
    CHECK(tool.Close() == AppStatus::Success);
    tool.app.reset();
    CHECK(tool.recording->WriteRecording(0) == 0);
    const mu::recording::Recording recorded = live.ReadRecording();
    CHECK(recorded.Commands() == 1);
    const std::string counts = "5 messages, 1 command, " + std::to_string(recorded.Ticks()) + " ticks and " +
                               std::to_string(recorded.Checkpoints()) + " checkpoint";
    CHECK(tool.LogMentions("wrote the recording to " + *tool.options.recordPath + ": " + counts));

    // Without the server, and with a map of a few cells, far from the character.
    ToolOfTest again("walk_replayed");
    again.options.replayPath = tool.options.recordPath;
    again.OpenAsMuClient(nullptr);
    // The session has nothing from the entry in the world until the order, 100 s after the start.
    again.now = 95.0;
    std::vector<GridCell> cells;
    while (!again.LogHas(kStaysOpen)) {
        REQUIRE(again.now < 110.0);
        again.FrameWithATick();
        if (again.client->WalkOfHero() != nullptr && (cells.empty() || cells.back() != again.CellOfWalk())) {
            cells.push_back(again.CellOfWalk());
        }
    }
    CHECK(cells ==
          std::vector<GridCell>{{.x = 145, .y = 123}, {.x = 144, .y = 124}, {.x = 144, .y = 125}, kEnd});
    CHECK(again.client->OrderWalk({.x = 1, .y = 1}) == OrderOutcome::NotInWorld);
    CHECK(again.LogHas("the replay reached the end of the recording, where the client ended it: every tick "
                       "and checkpoint matched"));
    CHECK(again.Close() == AppStatus::Success);
    CHECK(again.LogMentions("the replay checked " + counts));
}

namespace {

// The height, on the screen, of the middle of the only mark of a monster that the tools drew last over the
// map: the one of the leftmost corner of its diamond, between the panels at the two sides, which take a fifth
// and a quarter of the window. The corner in the list of what is drawn has the exact place, and a pixel would
// not.
[[nodiscard]] float HeightOfTheMonster(ToolOfTest& tool) {
    const auto width = static_cast<float>(tool.app->Window().Size().width);
    Vec2 leftmost{0.75F * width, 0.0F};
    for (const nexum::render::OverlayVertex& corner : tool.app->Tools().Overlay().Vertices()) {
        const bool isOfAMonster = corner.color == mu::maptool::kNpcOrMonsterMarkColor;
        if (isOfAMonster && corner.position.x > 0.21F * width && corner.position.x < leftmost.x) {
            leftmost = corner.position;
        }
    }
    REQUIRE(leftmost.y > 0.0F);
    return leftmost.y;
}

} // namespace

namespace {

// The middle of the mark of the character, which stands turned to the lower left, in what the tools drew last
// over the map: 7 pixels from the end of its color at the right and at the top, inside its ring and its edge.
[[nodiscard]] Vec2 PlaceOfTheHero(ToolOfTest& tool) {
    const auto width = static_cast<float>(tool.app->Window().Size().width);
    Vec2 corner{0.0F, 1.0e6F};
    for (const nexum::render::OverlayVertex& vertex : tool.app->Tools().Overlay().Vertices()) {
        const bool isOverTheMap = vertex.position.x > 0.21F * width && vertex.position.x < 0.75F * width;
        if (vertex.color == mu::maptool::kHeroMarkColor && isOverTheMap) {
            corner = {std::max(corner.x, vertex.position.x), std::min(corner.y, vertex.position.y)};
        }
    }
    REQUIRE(corner.x > 0.0F);
    return corner + Vec2{-7.0F, 7.0F};
}

// How many corners of the color of the character are drawn over the map: with its way, more than with only
// its mark.
[[nodiscard]] std::size_t CornersOfTheHero(ToolOfTest& tool) {
    const auto width = static_cast<float>(tool.app->Window().Size().width);
    return static_cast<std::size_t>(
        std::ranges::count_if(tool.app->Tools().Overlay().Vertices(), [width](const auto& vertex) {
            return vertex.color == mu::maptool::kHeroMarkColor && vertex.position.x > 0.21F * width &&
                   vertex.position.x < 0.75F * width;
        }));
}

} // namespace

TEST_CASE("[0009-CA-14] [0009-CA-12] a click with the right button on the window sends the request to walk "
          "in the next tick, with its bytes, and in the replay of the session the click does nothing") {
    constexpr GridCell kEnd{.x = 144, .y = 126};
    constexpr std::string_view kNotInAReplay =
        "O personagem não anda com o clique num replay: ele repete a gravação.";
    LiveTool live("click_recorded", std::nullopt, OpenField());
    ToolOfTest& tool = live.tool;
    live.WalkToTheWorld();
    tool.WaitForTheMap(kFirst);
    tool.FrameWithATick();
    tool.FrameWithATick();
    // One cell to the left of the character and three above it, at 16 pixels for each cell.
    tool.RightClick(PlaceOfTheHero(tool) + Vec2{-16.0F, -48.0F});
    CHECK(live.RequestsToWalk().empty());
    CHECK(tool.client->WalkOfHero()->Target() == kEnd);
    tool.FrameWithATick();
    // V2 of the knowledge center, a request of a real session (OnlineClientTest.cpp).
    const std::vector<session_messages::Bytes> request{
        session_messages::Make({0xC1, 0x08, 0xD4, 0x91, 0x7B, 0x53, 0x65, 0x50})};
    CHECK(live.RequestsToWalk() == request);
    live.transport->Message(session_messages::HeroWalked());
    for (int tick = 0; tick < 60; ++tick) {
        tool.FrameWithATick();
    }
    CHECK(tool.CellOfWalk() == kEnd);
    CHECK(live.RequestsToWalk() == request);
    CHECK_FALSE(Shows(tool.ShownText(), "O personagem não anda"));
    live.transport->Message(session_messages::NpcLeftTheView());
    tool.FrameWithATick();
    CHECK(tool.Close() == AppStatus::Success);
    tool.app.reset();
    CHECK(tool.recording->WriteRecording(0) == 0);
    CHECK(live.ReadRecording().Commands() == 1);

    ToolOfTest again("click_replayed");
    again.firstMap = OpenField();
    again.options.replayPath = tool.options.recordPath;
    again.OpenAsMuClient(nullptr);
    again.WaitForTheMap(kFirst);
    // The session has nothing from the entry in the world until the click, 100 s after the start.
    again.now = 95.0;
    std::vector<GridCell> cells;
    std::size_t cornersStanding = 0;
    std::size_t clicks = 0;
    while (!again.LogHas(kStaysOpen)) {
        REQUIRE(again.now < 110.0);
        again.FrameWithATick();
        if (cells.empty() || cells.back() != again.CellOfWalk()) {
            cells.push_back(again.CellOfWalk());
        }
        if (cells.size() == 1) {
            cornersStanding = CornersOfTheHero(again);
        } else if (cells.size() == 3 && clicks == 0) {
            // In the second step, its way is on the map, and a click changes nothing of it.
            ++clicks;
            CHECK(CornersOfTheHero(again) > cornersStanding);
            const nexum::platform::PixelSize size = again.app->Window().Size();
            again.RightClick(
                Vec2{0.5F * static_cast<float>(size.width), 0.6F * static_cast<float>(size.height)});
            CHECK(Shows(again.ShownText(), kNotInAReplay));
            CHECK_FALSE(again.client->WalkOfHero()->Target().has_value());
        }
    }
    CHECK(clicks == 1);
    CHECK(cells ==
          std::vector<GridCell>{{.x = 145, .y = 123}, {.x = 144, .y = 124}, {.x = 144, .y = 125}, kEnd});
    CHECK(again.LogHas("the replay reached the end of the recording, where the client ended it: every tick "
                       "and checkpoint matched"));
    CHECK(again.Close() == AppStatus::Success);
}

TEST_CASE("[0009-CA-15] the map tool draws whoever walks between two ticks, at each part of a tick that the "
          "frames of a fast screen show") {
    WalkingTool walking("walk_drawn");
    ToolOfTest& tool = walking.tool;
    tool.WaitForTheMap(kFirst);
    REQUIRE_FALSE(tool.client->NeedsMapOfHero());
    // Eight steps up of the monster, with a tick for each four frames. The frames before left some part of a
    // tick, which does not matter.
    walking.server->given = {mu::world::ObjectStartedWalking{
        .id = kMonster, .source = {140, 123}, .target = {140, 131}, .rotation = 1}};
    tool.FrameWithATick();
    tool.FrameWithATick();
    const auto quarterOfATick = [&tool] {
        tool.now += 0.01;
        REQUIRE(tool.app->Frame(Seconds{tool.now}, Seconds{0.01}, DrawsNothing()) == AppStatus::Continue);
    };
    // A frame shows what the ticks of the one before left.
    quarterOfATick();
    const float first = HeightOfTheMonster(tool);
    float height = first;
    int uneven = 0;
    for (int frame = 0; frame < 80; ++frame) {
        quarterOfATick();
        const float next = HeightOfTheMonster(tool);
        // A straight step has 100,000 units, a tick walks 12,000 and a cell has 16 pixels: 0.48 in a quarter.
        uneven += std::abs((height - next) - 0.48F) < 0.01F ? 0 : 1;
        height = next;
    }
    CHECK(uneven == 0);
    CHECK(first - height == doctest::Approx(80 * 0.48).epsilon(0.001));
}

TEST_CASE("[0009-CA-12] closing the map tool with an order that did not leave yet sends nothing") {
    WalkingTool walking("walk_closes");
    ToolOfTest& tool = walking.tool;
    tool.WaitForTheMap(kFirst);
    REQUIRE(tool.client->OrderWalk({.x = 145, .y = 130}) == OrderOutcome::Taken);
    // An event that waits for a tick, which the end of the session takes.
    walking.server->given = {world_events::Monster({0x1000}, 14, {140, 124})};
    REQUIRE(tool.app->Frame(Seconds{200.0}, Seconds{0.0}, DrawsNothing()) == AppStatus::Continue);
    REQUIRE(walking.server->given.empty());
    const std::size_t applied = walking.server->applied;
    CHECK(tool.Close() == AppStatus::Success);
    CHECK(walking.server->applied == applied + 1);
    CHECK(walking.server->walks.empty());
}

namespace {

// The line of the end of the session for a walk whose requests the server walked whole.
[[nodiscard]] std::string SummaryOfWalk(std::size_t cells, std::size_t requests) {
    return "the walk of the hero: cells walked: " + std::to_string(cells) +
           ", requests sent: " + std::to_string(requests) + ", confirmed: " + std::to_string(requests) +
           ", shortened: 0, corrected: 0, unanswered: 0, still waiting: 0, corrections of the position: 0";
}

constexpr std::string_view kStartOfTheSummary = "the walk of the hero: ";

// The character of the map tool with the round of --walk, one tick for each frame, and the cells that it
// walks, seen from outside.
struct RoundInTheTool {
    static constexpr GridCell kStart{.x = 145, .y = 123};
    static constexpr GridCell kLeft{.x = 144, .y = 126};
    static constexpr GridCell kRight{.x = 148, .y = 126};

    std::string firstMap = map_test_cache::PathOf(kFirst);
    WalkingTool walking;
    std::size_t cellsWalked = 0;
    GridCell last = kStart;

    explicit RoundInTheTool(std::string_view name) : walking(name, firstMap, {kLeft, kRight}) {
        walking.server->answersWalks = true;
    }

    void Tick() {
        walking.tool.FrameWithATick();
        const GridCell now = walking.tool.CellOfWalk();
        if (now != last) {
            ++cellsWalked;
        }
        last = now;
    }

    // Opens the map, and runs until the character has walked this many requests.
    void OpenTheMapAndWalk(std::size_t requests) {
        walking.tool.gate.open = true;
        const nexum::time::MonotonicClock clock;
        while (walking.tool.client->NeedsMapOfHero() && clock.Elapsed() < viewer_setup::kPatience) {
            CHECK(walking.server->walks.empty());
            Tick();
        }
        REQUIRE_FALSE(walking.tool.client->NeedsMapOfHero());
        // The first order goes in the tick of the frame that gave the map.
        CHECK(walking.server->walks.size() == 1);
        RunUntilItStandsAfter(requests);
    }

    // Runs until `done`, for at most a minute of the session, so a round that stops fails at once.
    void RunUntil(const std::function<bool()>& done) {
        const double latest = walking.tool.now + 60.0;
        while (!done()) {
            REQUIRE(walking.tool.now < latest);
            Tick();
        }
    }

    // Runs until the character stands at the end of the request with this number.
    void RunUntilItStandsAfter(std::size_t requests) {
        RunUntil([&] {
            return walking.server->walks.size() >= requests &&
                   !walking.tool.client->WalkOfHero()->Walk().IsWalking();
        });
        REQUIRE(walking.server->walks.size() == requests);
    }

    [[nodiscard]] std::vector<GridCell> Ends() const {
        std::vector<GridCell> ends;
        for (const mu::world::WalkCommand& walk : walking.server->walks) {
            ends.push_back(ServerInMemory::EndOf(walk));
        }
        return ends;
    }

    // The warnings and the errors of the log. The cache of the test has neither the data of the characters
    // nor the ground of the map in 3D, so there are always two, from the start of the tool.
    static constexpr std::size_t kWarningsOfTheStart = 2;
    [[nodiscard]] std::size_t Warnings() const {
        return static_cast<std::size_t>(
            std::ranges::count_if(walking.tool.sink.Entries(), [](const auto& entry) {
                return entry.level >= nexum::debug::LogLevel::Warning;
            }));
    }
};

} // namespace

TEST_CASE("[0009-CA-16] with --walk, the character of the map tool goes around the points until the program "
          "closes, also after a click, and the log then says what it walked") {
    using Tool = RoundInTheTool;
    RoundInTheTool round("round");
    ToolOfTest& tool = round.walking.tool;
    ServerInMemory& server = *round.walking.server;
    CHECK(tool.CountOfLog("the character goes around 2 points, as --walk asked, from when its map is open") ==
          1);
    // The worker holds the map, without which nobody looks for a way.
    tool.FramesUntil([&] { return tool.gate.started.load(); });
    tool.Frames(2);
    CHECK(server.walks.empty());

    round.OpenTheMapAndWalk(5);
    CHECK(round.Ends() ==
          std::vector<GridCell>{Tool::kLeft, Tool::kRight, Tool::kLeft, Tool::kRight, Tool::kLeft});
    CHECK(round.cellsWalked == 3 + (4 * 4));

    // A click on the window, on the way to the next point.
    round.RunUntil([&] { return server.walks.size() == 6; });
    round.Tick();
    REQUIRE(tool.client->WalkOfHero()->Target() == Tool::kRight);
    const platform::PixelSize size = tool.app->Window().Size();
    tool.RightClick(Vec2{0.5F * static_cast<float>(size.width), 0.6F * static_cast<float>(size.height)});
    const std::optional<GridCell> clicked = tool.client->WalkOfHero()->Target();
    REQUIRE(clicked.has_value());
    REQUIRE(clicked != Tool::kRight);
    REQUIRE(clicked != Tool::kLeft);
    round.Tick();
    round.RunUntil([&] { return tool.client->WalkOfHero()->Target() != clicked; });
    CHECK(tool.CellOfWalk() == *clicked);
    CHECK(round.Ends().back() == *clicked);
    const std::size_t requests = server.walks.size();
    round.RunUntilItStandsAfter(requests + 2);
    CHECK(round.Ends()[requests] == Tool::kRight);
    CHECK(round.Ends()[requests + 1] == Tool::kLeft);

    CHECK_FALSE(tool.LogMentions(kStartOfTheSummary));
    CHECK(tool.Close() == AppStatus::Success);
    CHECK(tool.CountOfLog(SummaryOfWalk(round.cellsWalked, requests + 2)) == 1);
    CHECK(round.Warnings() == Tool::kWarningsOfTheStart);
}

TEST_CASE("[0009-CA-16] the session that falls in the middle of the round ends it, and the log has the "
          "summary of the walk once") {
    RoundInTheTool round("round_falls");
    ToolOfTest& tool = round.walking.tool;
    ServerInMemory& server = *round.walking.server;
    round.OpenTheMapAndWalk(1);
    round.RunUntil([&] { return server.walks.size() == 2; });
    round.Tick();
    server.state = ServerState::Failed;
    round.Tick();
    CHECK(tool.CountOfLog(kStaysOpen) == 1);
    CHECK(tool.CountOfLog(SummaryOfWalk(round.cellsWalked, 2)) == 1);
    for (int tick = 0; tick < 100; ++tick) {
        round.Tick();
    }
    CHECK(server.walks.size() == 2);
    CHECK(tool.Close() == AppStatus::Failure);
    CHECK(tool.CountOfLog(SummaryOfWalk(round.cellsWalked, 2)) == 1);
    CHECK(round.Warnings() == RoundInTheTool::kWarningsOfTheStart);
}

TEST_CASE("[0009-CA-16] the requests of --walk leave with their bytes, and the recording keeps them") {
    LiveTool live("round_recorded", std::nullopt, OpenField(), {{.x = 144, .y = 126}, {.x = 145, .y = 123}});
    ToolOfTest& tool = live.tool;
    live.WalkToTheWorld();
    tool.FramesUntil([&] { return !live.RequestsToWalk().empty(); });
    // V2 of the knowledge center, a request of a real session (OnlineClientTest.cpp), and the way back: the
    // directions 1, 1 and 2, as those of V4 there, from (144, 126), with the rotation of the last one.
    const session_messages::Bytes there =
        session_messages::Make({0xC1, 0x08, 0xD4, 0x91, 0x7B, 0x53, 0x65, 0x50});
    const session_messages::Bytes back =
        session_messages::Make({0xC1, 0x08, 0xD4, 0x90, 0x7E, 0x23, 0x11, 0x20});
    CHECK(live.RequestsToWalk() == std::vector<session_messages::Bytes>{there});
    const auto ticksUntilTheRequest = [&](std::size_t count) {
        for (int tick = 0; tick < 100 && live.RequestsToWalk().size() < count; ++tick) {
            tool.FrameWithATick();
        }
    };
    live.transport->Message(session_messages::HeroWalked());
    ticksUntilTheRequest(2);
    CHECK(live.RequestsToWalk() == std::vector<session_messages::Bytes>{there, back});
    live.transport->Message(session_messages::WalkedBetween(kHero.value, 144, 126, 145, 123));
    ticksUntilTheRequest(3);
    CHECK(live.RequestsToWalk() == std::vector<session_messages::Bytes>{there, back, there});
    // The last answer comes in a frame without a tick, and only the end of the session applies it. The
    // character began the first step of that request.
    live.transport->Message(session_messages::HeroWalked());
    REQUIRE(tool.app->Frame(Seconds{tool.now}, Seconds{0.0}, DrawsNothing()) == AppStatus::Continue);
    CHECK(tool.client->WalkOfHero()->Counts().confirmed == 2);
    CHECK(tool.Close() == AppStatus::Success);
    CHECK(tool.CountOfLog(SummaryOfWalk(7, 3)) == 1);
    tool.app.reset();
    CHECK(tool.recording->WriteRecording(0) == 0);
    CHECK(live.ReadRecording().Commands() == 3);
}

namespace {

// The size of a map of the game.
constexpr nexum::gridrpg::GridSize kMapSize{.columns = 256, .rows = 256};
constexpr double kGroundHeight = 165.0;

// The files of a level ground as large as the ones of the game, without the attributes of its cells, which
// are the ones of OpenField.
[[nodiscard]] std::vector<map_test_cache::CacheFile> LevelGround() {
    return ground_test_cache::Without(ground_test_cache::FilesOf(ground_test_cache::PlainMap(1, kMapSize)),
                                      map_test_cache::PathOf(kFirst));
}

// Gives the tool a first map as large as the ones of the game, with a level ground.
void AddTheGround(ToolOfTest& tool) {
    tool.firstMap = OpenField();
    tool.ground = LevelGround();
}

// The point of the map, in cells, that the camera of the last frame of the tools is over, at 1,300: by the
// plan of the slice, the eye is at that distance along +X -Y, and 1,150 above the ground.
[[nodiscard]] Vec2 PointUnderTheCamera(const ToolOfTest& tool) {
    REQUIRE(tool.app->Tools().Sight().has_value());
    const nexum::core::DVec3 eye = tool.app->Tools().Sight()->camera.Eye();
    CHECK(std::abs(eye.z - (kGroundHeight + 1'150.0)) < 0.01);
    const double aside = 1'300.0 / std::sqrt(2.0);
    return {static_cast<float>((eye.x - aside) / 100.0), static_cast<float>((eye.y + aside) / 100.0)};
}

[[nodiscard]] bool IsAt(Vec2 one, Vec2 other) {
    return std::abs(one.x - other.x) < 0.001F && std::abs(one.y - other.y) < 0.001F;
}

// Frames in which no time goes by, until the ground is in the scene.
void WaitForTheGround(ToolOfTest& tool) {
    const nexum::time::MonotonicClock clock;
    while (!tool.app->Tools().ShowsGround() && clock.Elapsed() < viewer_setup::kPatience) {
        REQUIRE(tool.app->Frame(Seconds{tool.now}, Seconds{0.0}, DrawsNothing()) == AppStatus::Continue);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    REQUIRE(tool.app->Tools().ShowsGround());
}

} // namespace

TEST_CASE(
    "[0010-CA-20] the window of the map tool opens on the ground, over the cell of --at, with the water "
    "of the clock of the program, and says its first frame once") {
    ToolOfTest tool("ground");
    AddTheGround(tool);
    tool.options.at = GridCell{.x = 30, .y = 40};
    tool.Open({});
    const auto linesOfTheGround = [&tool] {
        return std::ranges::count_if(tool.sink.Entries(), [](const auto& entry) {
            return entry.message.starts_with("the first frame of the ground of world1 drew ");
        });
    };
    CHECK(linesOfTheGround() == 0);
    // The frames of the program, drawn into its window.
    tool.FramesUntil([&] { return linesOfTheGround() > 0; });
    tool.Frames(5);
    CHECK(linesOfTheGround() == 1);
    const nexum::render::FrameStats stats = tool.app->Window().LastFrameStats();
    CHECK(stats.ground.draws > 0);
    CHECK(stats.overlay.draws > 0);
    CHECK(IsAt(PointUnderTheCamera(tool), Vec2{30.5F, 40.5F}));

    // The time of the water is the one of the program, and not the one since the map opened.
    for (const double now : {3.0, 3.01, 700.0}) {
        CAPTURE(now);
        nexum::render::GroundMovement movement;
        std::size_t parts = 0;
        const auto look = [&](const nexum::render::SceneList& scene, const auto& /*tools*/) {
            movement = scene.Ground().movement;
            parts = scene.GroundParts().size();
            CHECK(scene.ClearColor() == mu::ground::kBackground);
            return nexum::core::Result<nexum::render::FrameOutcome>(nexum::render::FrameOutcome::Shown);
        };
        REQUIRE(tool.app->Frame(Seconds{now}, Seconds{0.01}, look) == AppStatus::Continue);
        CHECK(parts > 0);
        CHECK(movement == mu::ground::WaterMovementAt(Seconds{now}));
    }
    CHECK(tool.Close() == AppStatus::Success);
}

TEST_CASE("[0010-CA-20] in the window, the wheel takes the camera nearer with the ticks of the program, and "
          "another size of the window, or none, leaves it where it was") {
    ToolOfTest tool("ground_wheel");
    AddTheGround(tool);
    tool.Open({});
    WaitForTheGround(tool);
    const auto heightOfTheEye = [&tool] { return tool.app->Tools().Sight()->camera.Eye().z; };
    const auto area = [&tool] { return tool.app->Tools().Sight()->area; };
    REQUIRE(IsAt(PointUnderTheCamera(tool), Vec2{128.0F, 128.0F}));

    const nexum::render::ClipRect whole = area();
    platform::Event wheel = viewer_setup::WheelEvent(1.0F);
    wheel.window = tool.app->Window().PlatformWindow().Id();
    wheel.pointer = Vec2{static_cast<float>(whole.x) + 100.0F, static_cast<float>(whole.y) + 100.0F};
    REQUIRE(tool.app->OnEvent(wheel) == AppStatus::Continue);
    // Frames in which no time goes by take the turn, and the camera waits for the ticks.
    for (int frame = 0; frame < 3; ++frame) {
        REQUIRE(tool.app->Frame(Seconds{tool.now}, Seconds{0.0}, DrawsNothing()) == AppStatus::Continue);
    }
    CHECK(std::abs(heightOfTheEye() - (kGroundHeight + 1'150.0)) < 0.01);
    for (int tick = 0; tick < 60; ++tick) {
        tool.FrameWithATick();
    }
    CHECK(std::abs(heightOfTheEye() - (kGroundHeight + 1'050.0)) < 0.01);

    const auto resize = [&tool](nexum::platform::PixelSize size) {
        platform::Event event;
        event.kind = EventKind::WindowResized;
        event.window = tool.app->Window().PlatformWindow().Id();
        event.size = size;
        REQUIRE(tool.app->OnEvent(event) == AppStatus::Continue);
        for (int frame = 0; frame < 3; ++frame) {
            tool.FrameWithATick();
        }
    };
    resize({.width = 900, .height = 500});
    CHECK(area().width < whole.width);
    CHECK(area().height < whole.height);
    CHECK(std::abs(heightOfTheEye() - (kGroundHeight + 1'050.0)) < 0.01);
    resize({.width = 0, .height = 0});
    CHECK_FALSE(tool.app->Tools().ShowsGround());
    resize({.width = MapApp::kWindowWidth, .height = MapApp::kWindowHeight});
    CHECK(area() == whole);
    CHECK(std::abs(heightOfTheEye() - (kGroundHeight + 1'050.0)) < 0.01);
    CHECK(tool.Close() == AppStatus::Success);
}

TEST_CASE(
    "[0010-CA-20] in the window, the camera goes with the character of a live session at each part of a "
    "tick that the frames of a fast screen show") {
    ToolOfTest tool("ground_live");
    AddTheGround(tool);
    ServerInMemory& server = tool.OpenWithServer();
    server.answersWalks = true;
    EnterWorld(server, 0);
    tool.FrameWithATick();
    tool.FrameWithATick();
    WaitForTheGround(tool);
    CHECK(IsAt(PointUnderTheCamera(tool), Vec2{145.5F, 123.5F}));

    REQUIRE(tool.client->OrderWalk({.x = 155, .y = 123}) == OrderOutcome::Taken);
    tool.FrameWithATick();
    tool.FrameWithATick();
    const auto quarterOfATick = [&tool] {
        tool.now += 0.01;
        REQUIRE(tool.app->Frame(Seconds{tool.now}, Seconds{0.01}, DrawsNothing()) == AppStatus::Continue);
        return PointUnderTheCamera(tool);
    };
    // A frame shows what the ticks of the one before left.
    const Vec2 first = quarterOfATick();
    Vec2 point = first;
    int uneven = 0;
    for (int frame = 0; frame < 80; ++frame) {
        const Vec2 next = quarterOfATick();
        // A straight step has 100,000 units, and a tick walks 12,000: 0.03 of a cell in a quarter.
        uneven += IsAt(next, point + Vec2{0.03F, 0.0F}) ? 0 : 1;
        point = next;
    }
    CHECK(uneven == 0);
    CHECK(point.x - first.x == doctest::Approx(2.4).epsilon(0.001));
    CHECK(tool.Close() == AppStatus::Success);
}

TEST_CASE(
    "[0010-CA-20] in a replay of a real session, the camera is over the character in every frame, until "
    "the end of the recording and after it") {
    ToolOfTest tool("ground_replayed");
    AddTheGround(tool);
    tool.options.replayPath = NEXUM_REFERENCE_RECORDING;
    tool.OpenAsMuClient(nullptr);
    // The recording starts with the program, and its ticks go by as the test says.
    tool.now = 1.0;
    tool.FrameWithATick();
    tool.FrameWithATick();
    WaitForTheGround(tool);
    std::vector<GridCell> cells;
    std::size_t away = 0;
    int after = 0;
    while (after < 10) {
        REQUIRE(tool.now < 40.0);
        // The tools draw what the ticks of the frame before left, which whole ticks leave at their start.
        const auto* const walk =
            tool.client->WalkOfHero() != nullptr ? &tool.client->WalkOfHero()->Walk() : nullptr;
        REQUIRE(walk != nullptr);
        const Vec2 expected = walking_world::MiddleOf(walk->PositionBefore());
        if (cells.empty() || cells.back() != walk->Cell()) {
            cells.push_back(walk->Cell());
        }
        tool.FrameWithATick();
        away += IsAt(PointUnderTheCamera(tool), expected) ? 0U : 1U;
        after += tool.LogHas(kStaysOpen) ? 1 : 0;
    }
    CHECK(away == 0);
    // The character of the recording walks its 8 requests.
    CHECK(cells.size() > 20);
    CHECK(
        tool.LogHas("the replay reached the end of the recording, where the client ended it: every tick and "
                    "checkpoint matched"));
    CHECK(tool.Close() == AppStatus::Success);
}

TEST_CASE(
    "[0010-CA-20] the map tool closes while a worker reads the ground, and while the ground goes to the "
    "GPU") {
    ToolOfTest tool("ground_closed");
    AddTheGround(tool);
    SUBCASE("while a worker reads it") {
        tool.Open({}, ground_test_cache::HeightPath(1));
        tool.FramesUntil([&tool] { return tool.gate.started.load(); });
        // The program waits for the worker, which goes on only when the gate opens.
        std::thread opener([&tool] {
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            tool.gate.open = true;
        });
        CHECK(tool.Close() == AppStatus::Success);
        tool.app.reset();
        opener.join();
    }
    SUBCASE("while it goes to the GPU") {
        tool.Open({});
        tool.FramesUntil([&tool] {
            const mu::ground::AskedGround& asked = *tool.app->Tools().Ground();
            return asked.state == mu::ground::AskedGroundState::Sending ||
                   asked.state == mu::ground::AskedGroundState::Ready;
        });
        CHECK(tool.Close() == AppStatus::Success);
        tool.app.reset();
    }
    for (const auto& entry : tool.sink.Entries()) {
        CHECK(entry.level != nexum::debug::LogLevel::Error);
        CHECK_FALSE(entry.message.starts_with("the ground of world1 is not drawn"));
    }
}

TEST_CASE("[0010-CA-21] a click with the right button on the ground in the window sends the request of the "
          "click on "
          "the map from above, byte by byte, and the camera goes with the character to the cell") {
    constexpr GridCell kEnd{.x = 144, .y = 126};
    LiveTool live("ground_click", std::nullopt, OpenField(), {}, LevelGround());
    ToolOfTest& tool = live.tool;
    live.WalkToTheWorld();
    tool.FrameWithATick();
    tool.FrameWithATick();
    WaitForTheGround(tool);
    REQUIRE(IsAt(PointUnderTheCamera(tool), Vec2{145.5F, 123.5F}));
    const auto place = camera_of_the_plan::PlaceOf(
        {.target = {14'550.0, 12'350.0, kGroundHeight}, .area = tool.app->Tools().Sight()->area},
        {14'450.0, 12'650.0, kGroundHeight});
    REQUIRE(place.has_value());
    tool.RightClick(*place);
    CHECK(live.RequestsToWalk().empty());
    CHECK(tool.client->WalkOfHero()->Target() == kEnd);
    tool.FrameWithATick();
    // V2 of the knowledge center, as in the click on the map from above.
    const std::vector<session_messages::Bytes> request{
        session_messages::Make({0xC1, 0x08, 0xD4, 0x91, 0x7B, 0x53, 0x65, 0x50})};
    CHECK(live.RequestsToWalk() == request);
    live.transport->Message(session_messages::HeroWalked());
    for (int tick = 0; tick < 60; ++tick) {
        tool.FrameWithATick();
    }
    CHECK(tool.CellOfWalk() == kEnd);
    CHECK(IsAt(PointUnderTheCamera(tool), Vec2{144.5F, 126.5F}));
    CHECK(live.RequestsToWalk() == request);
    CHECK_FALSE(Shows(tool.ShownText(), "O personagem não anda"));
    CHECK(tool.Close() == AppStatus::Success);
}
