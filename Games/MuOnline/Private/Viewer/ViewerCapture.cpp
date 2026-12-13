#include "Mu/Viewer/ViewerCapture.hpp"

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>

#include "Nexum/Assets/ModelLoader.hpp"
#include "Nexum/Core/Assert.hpp"
#include "Nexum/Jobs/JobSystem.hpp"
#include "Nexum/Platform/Wait.hpp"
#include "Nexum/Render/FrameStats.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/TextureStore.hpp"
#include "Nexum/Time/MonotonicClock.hpp"

namespace mu::viewer {

namespace core = nexum::core;
namespace render = nexum::render;
using nexum::time::Seconds;

namespace {

constexpr nexum::debug::LogCategory kViewerCategory{"viewer"};

// 5 ticks of 40 ms, the most one frame runs: 2 of them reach tick 10.
constexpr int kLongFrames = 2;
constexpr Seconds kLongFrame{0.2};
// Half a tick, for α 0.5.
constexpr Seconds kHalfTick{0.02};
// The frames of a capture have no wall time: the reports of the ticks never come.
constexpr Seconds kNoTime{0.0};
// How long the capture waits between two frames while a worker reads the model.
constexpr std::chrono::milliseconds kLoadingPause{1};

// The meshes of one model that a scene draws, and a texture for each of their materials, with the
// checkerboard of the loader, as in the window of the viewer.
constexpr auto kMeshCapacity = static_cast<std::uint32_t>(render::SceneList::kMaxDraws);
constexpr std::uint32_t kTextureCapacity = kMeshCapacity + 1;

// Frames without ticks until the model is shown.
[[nodiscard]] core::Result<void> WaitForTheModel(ModelViewer& viewer, const std::string& name) {
    const nexum::time::MonotonicClock clock;
    while (true) {
        if (auto framed = viewer.Frame(kNoTime, kNoTime, kCaptureSize); !framed) {
            return framed;
        }
        if (!viewer.Loading()) {
            // The window goes on without a model that cannot be opened, but the capture of a proof fails, so
            // the proof fails too (the decision of the owner in slice 5, T19).
            if (!viewer.ModelShown()) {
                return core::MakeError(viewer.Failure() ? viewer.Failure()->reason
                                                        : "the model " + name + " was not shown");
            }
            return {};
        }
        if (clock.Elapsed() >= kCaptureLoadingPatience) {
            return core::MakeError("the model " + name + " did not load within " +
                                   std::to_string(static_cast<int>(kCaptureLoadingPatience.count())) + " s");
        }
        nexum::platform::WaitFor(kLoadingPause);
    }
}

} // namespace

core::Result<void> RunToTheCapture(ModelViewer& viewer) {
    for (int frame = 0; frame < kLongFrames; ++frame) {
        if (auto framed = viewer.Frame(kNoTime, kLongFrame, kCaptureSize); !framed) {
            return framed;
        }
    }
    return viewer.Frame(kNoTime, kHalfTick, kCaptureSize);
}

core::Result<core::Image> CaptureModel(render::GpuDevice& device, const CaptureSource& source,
                                       nexum::debug::Logger& log) {
    NEXUM_ASSERT(source.vfs != nullptr);
    // Declared in this order so they end in the reverse one: the viewer gives the model back to the loader,
    // the loader gives its meshes and textures back to the stores, and the workers stop before the stores
    // and the VFS of the source go.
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
    nexum::assets::ModelLoader loader(**workers, *source.vfs, *meshes, *textures);
    const std::unique_ptr<ModelViewer> viewer =
        ModelViewer::Start(**workers, loader, source.textureFolders, log, kNoTime);
    if (auto opened = viewer->Open(source.name); !opened) {
        return tl::unexpected(opened.error());
    }
    if (auto shown = WaitForTheModel(*viewer, source.name); !shown) {
        return tl::unexpected(shown.error());
    }
    if (auto ran = RunToTheCapture(*viewer); !ran) {
        return tl::unexpected(ran.error());
    }
    auto target = render::OffscreenTarget::Create(device, kCaptureSize);
    if (!target) {
        return tl::unexpected(target.error());
    }
    if (auto drawn = target->DrawScene(viewer->Scene(), *meshes, *textures); !drawn) {
        return tl::unexpected(drawn.error());
    }
    const render::FrameStats stats = target->LastFrameStats();
    log.Info(kViewerCategory, "the capture of the model " + source.name + " drew " +
                                  std::to_string(stats.draws) + " meshes with " +
                                  std::to_string(stats.triangles) + " triangles, at tick " +
                                  std::to_string(viewer->Ticks().ElapsedTicks()) + " with alpha 0.5");
    return target->ReadImage();
}

} // namespace mu::viewer
