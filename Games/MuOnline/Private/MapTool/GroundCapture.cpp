#include "Mu/MapTool/GroundCapture.hpp"

#include <chrono>
#include <cstdint>
#include <functional>
#include <string>

#include "MapLog.hpp"
#include "Mu/CountText.hpp"
#include "Mu/Ground/GroundLoading.hpp"
#include "Mu/Ground/GroundNumbers.hpp"
#include "Mu/Ground/GroundScene.hpp"
#include "Mu/Ground/GroundWater.hpp"
#include "Mu/MapTool/GroundView.hpp"
#include "Mu/MapTool/MapList.hpp"
#include "Nexum/Jobs/JobSystem.hpp"
#include "Nexum/Platform/Wait.hpp"
#include "Nexum/Render/FrameStats.hpp"
#include "Nexum/Render/GroundStore.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/TextureStore.hpp"
#include "Nexum/Time/MonotonicClock.hpp"

namespace mu::maptool {

namespace core = nexum::core;
namespace render = nexum::render;

namespace {

// How long the capture waits before it looks again at what the workers read.
constexpr std::chrono::milliseconds kReadingPause{1};
// The ground has a store of its own, and the others have at least one place.
constexpr std::uint32_t kNoRoom = 1;

// Completes the jobs that ended until `done`, or refuses, with what was not done in time.
[[nodiscard]] core::Result<void> WaitUntil(nexum::jobs::JobSystem& workers, const std::string& what,
                                           const std::function<bool()>& done) {
    const nexum::time::MonotonicClock clock;
    while (!done()) {
        if (clock.Elapsed() >= kGroundCapturePatience) {
            return core::MakeError(what + " did not load within " +
                                   std::to_string(static_cast<int>(kGroundCapturePatience.count())) + " s");
        }
        nexum::platform::WaitFor(kReadingPause);
        static_cast<void>(workers.Poll());
    }
    return {};
}

// Has the ground of the first map of the cache whole on the GPU.
[[nodiscard]] core::Result<void> LoadTheFirstMap(nexum::jobs::JobSystem& workers, const MapList& list,
                                                 ground::GroundLoading& loading) {
    if (auto listed = WaitUntil(workers, "the list of the maps",
                                [&list] { return list.State() != MapListState::Reading; });
        !listed) {
        return listed;
    }
    if (list.State() != MapListState::Listed) {
        return core::MakeError("the list of the maps is not there: " + list.Refusal());
    }
    loading.Open(list.Maps().front());
    const auto isOver = [&loading] {
        loading.Step();
        const ground::AskedGroundState state = loading.Asked().state;
        return state == ground::AskedGroundState::Ready || state == ground::AskedGroundState::Refused;
    };
    if (auto loaded = WaitUntil(workers, "the ground of the first map", isOver); !loaded) {
        return loaded;
    }
    if (!loading.Asked().ground) {
        return core::MakeError("the ground of the first map cannot be drawn: " + loading.Asked().refusal);
    }
    return {};
}

} // namespace

core::Result<core::Image> CaptureGround(render::GpuDevice& device, const nexum::assets::Vfs& cache,
                                        std::optional<nexum::gridrpg::GridCell> at,
                                        nexum::debug::Logger& log) {
    // Declared in this order so they end in the reverse one: the loading gives the ground back to its store,
    // and the workers stop after it.
    auto meshes = render::MeshStore::Create(device, kNoRoom);
    if (!meshes) {
        return tl::unexpected(meshes.error());
    }
    auto textures = render::TextureStore::Create(device, kNoRoom);
    if (!textures) {
        return tl::unexpected(textures.error());
    }
    auto grounds = render::GroundStore::Create(device, ground::kGroundRoom);
    if (!grounds) {
        return tl::unexpected(grounds.error());
    }
    auto target = render::OffscreenTarget::Create(device, kGroundCaptureSize);
    if (!target) {
        return tl::unexpected(target.error());
    }
    auto workers = nexum::jobs::JobSystem::Start(nexum::jobs::JobSystemOptions{});
    if (!workers) {
        return core::MakeError("could not start the workers: " + workers.error().message);
    }
    const MapList list(**workers, &cache, log);
    ground::GroundLoading loading(**workers, &cache, *grounds, log);
    if (auto loaded = LoadTheFirstMap(**workers, list, loading); !loaded) {
        return tl::unexpected(loaded.error());
    }
    const ground::LoadedGround& loaded = *loading.Asked().ground;
    GroundView view(at);
    view.StartFrame(kGroundCaptureSize, 0.0F);
    const GroundSight& sight =
        view.See(loaded.heights,
                 {.x = 0, .y = 0, .width = kGroundCaptureSize.width, .height = kGroundCaptureSize.height});
    render::SceneList scene(ground::kBackground);
    ground::ShowGround(loaded, sight.viewProjection, ground::WaterMovementAt(kGroundCaptureMoment), scene);
    if (auto drawn = target->DrawScene(scene, *meshes, *textures, *grounds); !drawn) {
        return tl::unexpected(drawn.error());
    }
    const render::PassStats stats = target->LastFrameStats().ground;
    log.Info(kMapCategory, "the capture of the ground of world" + std::to_string(loading.Asked().map.folder) +
                               " drew " + Counted(stats.draws, "part", "parts") + " with " +
                               std::to_string(stats.triangles) + " triangles");
    return target->ReadImage();
}

core::Result<core::Image> CaptureGroundProofScene(render::GpuDevice& device, nexum::debug::Logger& log) {
    const auto cache = MakeGroundProofScene();
    if (!cache) {
        return tl::unexpected(cache.error());
    }
    return CaptureGround(device, **cache, std::nullopt, log);
}

} // namespace mu::maptool
