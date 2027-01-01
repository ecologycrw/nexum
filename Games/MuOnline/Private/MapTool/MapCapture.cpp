#include "Mu/MapTool/MapCapture.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "MapLog.hpp"
#include "Mu/MapTool/MapList.hpp"
#include "Mu/MapTool/MapOpening.hpp"
#include "Mu/MapTool/MapTools.hpp"
#include "Mu/Online/OnlineClient.hpp"
#include "Mu/Online/ServerAdapter.hpp"
#include "Mu/Session/SessionEpoch.hpp"
#include "Mu/World/EventQueue.hpp"
#include "Mu/World/WalkCommand.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/Jobs/JobSystem.hpp"
#include "Nexum/Platform/Wait.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/TextureStore.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "Nexum/Time/TickClock.hpp"

namespace mu::maptool {

namespace core = nexum::core;
namespace render = nexum::render;
using nexum::time::Seconds;

namespace {

// The time of every frame of the capture, and how far each one is from a tick to the next one: half way, as
// in the other proof scenes, so what is drawn is between the places of two ticks.
constexpr Seconds kFrameTime{0.04};
constexpr float kAlpha = 0.5F;
// The frames of the tools with the map open and the cell chosen, the last of which is the capture. ImGui
// makes the windows of the panels in the first ones; the image is the same from the second on, and the others
// are room to spare.
constexpr int kSettlingFrames = 6;
// How long the capture waits before it looks again at what the workers read.
constexpr std::chrono::milliseconds kReadingPause{1};
// The tools draw no mesh, and a store has at least one place.
constexpr std::uint32_t kMeshCapacity = 1;
// The image of the map and the textures of ImGui: the atlas of its letters, with room for the larger ones
// that take its place.
constexpr std::uint32_t kTextureCapacity = 32;

// The server of the scene: in the world from the start, it says what the scene has it say, and lets every
// order of the player leave. It never answers one, and the capture ends long before the client would give up
// on an answer (rules::kPredictionLimits).
class ProofServer final : public online::ServerAdapter {
public:
    // What it says in the next tick.
    void Say(std::vector<world::WorldEvent> events) { m_toSay = std::move(events); }

    void Start(Seconds /*now*/) override {}
    void TakeEvents(Seconds /*now*/, world::EventQueue& events) override {
        for (const world::WorldEvent& event : m_toSay) {
            events.Push(CurrentEpoch(), event);
        }
        m_toSay.clear();
    }
    void AdvanceClock(Seconds /*now*/) override {}
    [[nodiscard]] bool TakesOrders() const noexcept override { return true; }
    [[nodiscard]] std::optional<world::WalkCommand> TakeCommand() override { return std::nullopt; }
    [[nodiscard]] bool Walk(const world::WalkCommand& /*command*/, Seconds /*now*/) override { return true; }
    void TickEnded(const world::WorldView& /*view*/, const online::TickCounts& /*counts*/,
                   Seconds /*now*/) override {}
    [[nodiscard]] session::SessionEpoch CurrentEpoch() const noexcept override { return {}; }
    [[nodiscard]] online::ServerStatus Status() const noexcept override {
        return {.state = online::ServerState::InWorld, .reason = {}};
    }
    [[nodiscard]] std::string Summary(Seconds /*now*/) const override { return {}; }

private:
    std::vector<world::WorldEvent> m_toSay;
};

// The session of the scene: the online client of the program, which walks, with the server of the scene. Its
// time is only the one of its ticks.
class ProofSession {
public:
    explicit ProofSession(nexum::debug::Logger& log) : m_client(m_server, log, std::nullopt) {
        m_client.Start(m_now);
    }

    // One tick, in the steps of the frame of the program, in which the server says these events.
    void Tick(std::vector<world::WorldEvent> said = {}) {
        m_server.Say(std::move(said));
        m_now += nexum::time::kTickDuration;
        m_client.TakeEvents(m_now);
        m_client.AdvanceClock(m_now);
        m_client.Tick(m_now);
    }

    [[nodiscard]] online::OnlineClient& Client() noexcept { return m_client; }
    [[nodiscard]] SessionInView InView() noexcept {
        return {.server = &m_server, .world = &m_client.View(), .client = &m_client};
    }

private:
    ProofServer m_server;
    online::OnlineClient m_client;
    Seconds m_now{0.0};
};

[[nodiscard]] core::Result<void> FrameOf(MapTools& tools) {
    return tools.Frame({.width = kMapCaptureSize.width, .height = kMapCaptureSize.height}, kFrameTime,
                       kAlpha);
}

// Waits, without frames, for the workers to read the list and the map that the first frame asked for, so the
// capture always has the same frames.
[[nodiscard]] core::Result<void> WaitForTheMap(const MapTools& tools, nexum::jobs::JobSystem& workers) {
    const nexum::time::MonotonicClock clock;
    const MapList& list = tools.List();
    const AskedMap& asked = tools.Opening().Asked();
    while (list.State() == MapListState::Reading || asked.state == AskedMapState::Reading) {
        if (clock.Elapsed() >= kMapCapturePatience) {
            return core::MakeError("the map did not open within " +
                                   std::to_string(static_cast<int>(kMapCapturePatience.count())) + " s");
        }
        nexum::platform::WaitFor(kReadingPause);
        static_cast<void>(workers.Poll());
    }
    if (list.State() != MapListState::Listed) {
        return core::MakeError("the list of the maps is not there: " + list.Refusal());
    }
    if (asked.state != AskedMapState::Open) {
        return core::MakeError("the map did not open: " + asked.refusal);
    }
    return {};
}

// Everybody walks until the moment of the scene, on the map that is open: the character, by the same order as
// a click gives, and the others, as the server says.
[[nodiscard]] core::Result<void> RunTheWalks(ProofSession& session, const MapTools& tools,
                                             const MapProofScene& scene) {
    online::OnlineClient& client = session.Client();
    if (const nexum::gridrpg::AttributeGrid* const cells = tools.GridOfHero()) {
        client.SetMapOfHero(*cells);
    }
    if (client.OrderWalk(scene.target) != online::OrderOutcome::Taken) {
        return core::MakeError("the character did not take the order to walk");
    }
    session.Tick(scene.walks);
    for (int tick = 1; tick < scene.walkTicks; ++tick) {
        session.Tick();
    }
    return {};
}

// Runs the session and the tools until what the capture draws: the map open, everybody at their moment of the
// walks, the cell of the character chosen and the panels laid out.
[[nodiscard]] core::Result<void> RunToTheCapture(MapTools& tools, ProofSession& session,
                                                 const MapProofScene& scene,
                                                 nexum::jobs::JobSystem& workers) {
    session.Tick(scene.entry);
    if (auto framed = FrameOf(tools); !framed) {
        return framed;
    }
    if (auto opened = WaitForTheMap(tools, workers); !opened) {
        return opened;
    }
    if (auto walked = RunTheWalks(session, tools, scene); !walked) {
        return walked;
    }
    tools.ChooseCell(scene.heroCell);
    for (int frame = 0; frame < kSettlingFrames; ++frame) {
        if (auto framed = FrameOf(tools); !framed) {
            return framed;
        }
    }
    if (tools.ShownMap() == nullptr) {
        return core::MakeError("the image of the map is not in the frame of the tools");
    }
    return {};
}

// Draws the last frame of the tools without a window, over a black scene with nothing in it, which the panels
// cover whole, writes to the log what was drawn, and reads the image back.
[[nodiscard]] core::Result<core::Image> DrawTheCapture(render::GpuDevice& device, const MapTools& tools,
                                                       const render::MeshStore& meshes,
                                                       const render::TextureStore& textures,
                                                       nexum::debug::Logger& log) {
    auto target = render::OffscreenTarget::Create(device, kMapCaptureSize);
    if (!target) {
        return tl::unexpected(target.error());
    }
    if (auto drawn = target->DrawScene(render::SceneList(), meshes, textures, tools.Overlay()); !drawn) {
        return tl::unexpected(drawn.error());
    }
    log.Info(kMapCategory, "the capture of the proof scene drew the tools with " +
                               std::to_string(target->LastFrameStats().overlay.draws) + " commands");
    return target->ReadImage();
}

} // namespace

core::Result<core::Image> CaptureMapProofScene(render::GpuDevice& device, nexum::debug::Logger& log) {
    auto scene = MakeMapProofScene();
    if (!scene) {
        return tl::unexpected(scene.error());
    }
    const core::Result<characters::CharactersData> characters = std::move(scene->characters);
    // Declared in this order so they end in the reverse one: the tools give their textures back to the store,
    // and the workers stop before the stores, the session and the cache of the scene go.
    ProofSession session(log);
    auto meshes = render::MeshStore::Create(device, kMeshCapacity);
    if (!meshes) {
        return tl::unexpected(meshes.error());
    }
    auto textures = render::TextureStore::Create(device, kTextureCapacity);
    if (!textures) {
        return tl::unexpected(textures.error());
    }
    auto workers = nexum::jobs::JobSystem::Start(nexum::jobs::JobSystemOptions{});
    if (!workers) {
        return core::MakeError("could not start the workers: " + workers.error().message);
    }
    MapTools tools(**workers, scene->cache.get(), session.InView(), characters,
                   ToolsOnGpu{.textures = &*textures}, log);
    if (auto ran = RunToTheCapture(tools, session, *scene, **workers); !ran) {
        return tl::unexpected(ran.error());
    }
    return DrawTheCapture(device, tools, *meshes, *textures, log);
}

} // namespace mu::maptool
