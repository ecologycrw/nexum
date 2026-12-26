#include "Mu/MapTool/MapCapture.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

#include "MapLog.hpp"
#include "Mu/MapTool/MapList.hpp"
#include "Mu/MapTool/MapOpening.hpp"
#include "Mu/MapTool/MapTools.hpp"
#include "Mu/Online/ServerAdapter.hpp"
#include "Mu/Session/SessionEpoch.hpp"
#include "Mu/World/WalkCommand.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/Jobs/JobSystem.hpp"
#include "Nexum/Platform/Wait.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/TextureStore.hpp"
#include "Nexum/Time/MonotonicClock.hpp"

namespace mu::maptool {

namespace core = nexum::core;
namespace render = nexum::render;
using nexum::time::Seconds;

namespace {

// The time of every frame of the capture, and how far each one is from a tick to the next one.
constexpr Seconds kFrameTime{0.04};
constexpr float kAlpha = 0.0F;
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

// The server of the scene: it only says that the session is in the world, whose view the capture feeds.
class ProofServer final : public online::ServerAdapter {
public:
    void Start(Seconds /*now*/) override {}
    void TakeEvents(Seconds /*now*/, world::EventQueue& /*events*/) override {}
    void AdvanceClock(Seconds /*now*/) override {}
    [[nodiscard]] bool TakesOrders() const noexcept override { return false; }
    [[nodiscard]] std::optional<world::WalkCommand> TakeCommand() override { return std::nullopt; }
    [[nodiscard]] bool Walk(const world::WalkCommand& /*command*/, Seconds /*now*/) override { return false; }
    void TickEnded(const world::WorldView& /*view*/, const online::TickCounts& /*counts*/,
                   Seconds /*now*/) override {}
    [[nodiscard]] session::SessionEpoch CurrentEpoch() const noexcept override { return {}; }
    [[nodiscard]] online::ServerStatus Status() const noexcept override {
        return {.state = online::ServerState::InWorld, .reason = {}};
    }
    [[nodiscard]] std::string Summary(Seconds /*now*/) const override { return {}; }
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

// Runs the tools until what the capture draws: the map open, the cell of the character chosen and the panels
// laid out.
[[nodiscard]] core::Result<void> RunToTheCapture(MapTools& tools, const MapProofScene& scene,
                                                 nexum::jobs::JobSystem& workers) {
    if (auto framed = FrameOf(tools); !framed) {
        return framed;
    }
    if (auto opened = WaitForTheMap(tools, workers); !opened) {
        return opened;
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
    const ProofServer server;
    world::WorldView view(log);
    for (const world::WorldEvent& event : scene->events) {
        view.Apply(event);
    }
    // Declared in this order so they end in the reverse one: the tools give their textures back to the store,
    // and the workers stop before the stores and the cache of the scene go.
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
    MapTools tools(**workers, scene->cache.get(),
                   SessionInView{.server = &server, .world = &view, .client = nullptr}, characters, *textures,
                   log);
    if (auto ran = RunToTheCapture(tools, *scene, **workers); !ran) {
        return tl::unexpected(ran.error());
    }
    return DrawTheCapture(device, tools, *meshes, *textures, log);
}

} // namespace mu::maptool
