#include "Mu/Viewer/ViewerCapture.hpp"

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Mu/Viewer/FigureOpening.hpp"
#include "Mu/Viewer/ViewerTools.hpp"
#include "Nexum/AssetLoading/ModelLoader.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Core/Assert.hpp"
#include "Nexum/Jobs/JobSystem.hpp"
#include "Nexum/Platform/Wait.hpp"
#include "Nexum/Platform/Window.hpp"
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
// The frames of the tools without ticks before those that run to the capture: ImGui lays the panels out in
// the first, and puts the background under the menu from the second (the notes of T14 of slice 5), and the
// inspector of a model makes room for its lines in its first frame with the model (T21).
constexpr int kToolsSettlingFrames = 3;

// The meshes of one model that a scene draws, and a texture for each of their materials, with the
// checkerboard of the loader, as in the window of the viewer.
constexpr auto kMeshCapacity = static_cast<std::uint32_t>(render::SceneList::kMaxDraws);
constexpr std::uint32_t kTextureCapacity = kMeshCapacity + 1;

// What a capture draws with. They end in the reverse order of the members: the tools give the textures of
// ImGui back to the store, the viewer gives the model back to the loader, the loader gives its meshes and
// textures back to the stores, and the workers stop before the stores and the VFS of the source go.
struct CaptureParts {
    render::MeshStore meshes;
    render::TextureStore textures;
    std::unique_ptr<nexum::jobs::JobSystem> workers;
    std::unique_ptr<nexum::asset_loading::ModelLoader> loader;
    std::unique_ptr<ModelViewer> viewer;
    // Only in the capture with the tools.
    std::unique_ptr<ViewerTools> tools;
    // The size of the capture.
    render::TargetSize size;
};

// Starts the stores, the workers, the loader and the viewer of a capture of the models of `vfs`, whose
// textures the viewer looks for in `textureFolders`, as ModelViewer::Start takes them, and, with `toolsData`,
// the tools of the viewer, without a cache and with those data of the characters, with room in the store for
// the textures of ImGui; null for a capture without the tools.
[[nodiscard]] core::Result<std::unique_ptr<CaptureParts>>
StartParts(render::GpuDevice& device, nexum::assets::Vfs& vfs, const std::vector<std::string>& textureFolders,
           const core::Result<characters::CharactersData>* toolsData, nexum::debug::Logger& log) {
    const bool withTools = toolsData != nullptr;
    auto meshes = render::MeshStore::Create(device, kMeshCapacity);
    if (!meshes) {
        return tl::unexpected(meshes.error());
    }
    const std::uint32_t textureCapacity =
        withTools ? kTextureCapacity + ViewerTools::kGuiTextureRoom : kTextureCapacity;
    auto textures = render::TextureStore::Create(device, textureCapacity);
    if (!textures) {
        return tl::unexpected(textures.error());
    }
    auto workers = nexum::jobs::JobSystem::Start(nexum::jobs::JobSystemOptions{});
    if (!workers) {
        return core::MakeError("could not start the workers: " + workers.error().message);
    }
    auto parts = std::make_unique<CaptureParts>(CaptureParts{
        .meshes = std::move(*meshes),
        .textures = std::move(*textures),
        .workers = std::move(*workers),
        .loader = nullptr,
        .viewer = nullptr,
        .tools = nullptr,
        .size = withTools ? kToolsCaptureSize : kCaptureSize,
    });
    parts->loader = std::make_unique<nexum::asset_loading::ModelLoader>(*parts->workers, vfs, parts->meshes,
                                                                        parts->textures);
    parts->viewer = ModelViewer::Start(*parts->workers, *parts->loader, textureFolders, log, kNoTime);
    if (withTools) {
        parts->tools = std::make_unique<ViewerTools>(*parts->viewer, *parts->workers, nullptr, *toolsData,
                                                     parts->textures, log);
    }
    return parts;
}

// A frame of a capture of `size`: the tools, when there are, and then the viewer, as the window runs them,
// `sincePrevious` after the frame before.
[[nodiscard]] core::Result<void> CaptureFrame(ModelViewer& viewer, ViewerTools* tools,
                                              render::TargetSize size, Seconds sincePrevious) {
    if (tools != nullptr) {
        const nexum::platform::PixelSize target{.width = size.width, .height = size.height};
        if (auto drawn = tools->Frame(target, sincePrevious); !drawn) {
            return drawn;
        }
    }
    return viewer.Frame(kNoTime, sincePrevious, size);
}

// What RunToTheCapture does, with the tools when there are.
[[nodiscard]] core::Result<void> RunTheFramesToTheCapture(ModelViewer& viewer, ViewerTools* tools,
                                                          render::TargetSize size) {
    for (int frame = 0; frame < kLongFrames; ++frame) {
        if (auto framed = CaptureFrame(viewer, tools, size, kLongFrame); !framed) {
            return framed;
        }
    }
    return CaptureFrame(viewer, tools, size, kHalfTick);
}

// Frames of the viewer without ticks, and without the tools, until the figure is shown. `figure` names it for
// the reason of a refusal: "the model proof/puppet".
[[nodiscard]] core::Result<void> WaitForTheFigure(CaptureParts& parts, const std::string& figure) {
    ModelViewer& viewer = *parts.viewer;
    const nexum::time::MonotonicClock clock;
    while (true) {
        if (auto framed = viewer.Frame(kNoTime, kNoTime, parts.size); !framed) {
            return framed;
        }
        if (!viewer.Loading()) {
            // The window goes on without a model that cannot be opened, but the capture of a proof fails, so
            // the proof fails too (the decision of the owner in slice 5, T19).
            if (!viewer.ModelShown()) {
                return core::MakeError(viewer.Failure() ? viewer.Failure()->reason
                                                        : figure + " was not shown");
            }
            return {};
        }
        if (clock.Elapsed() >= kCaptureLoadingPatience) {
            return core::MakeError(figure + " did not load within " +
                                   std::to_string(static_cast<int>(kCaptureLoadingPatience.count())) + " s");
        }
        nexum::platform::WaitFor(kLoadingPause);
    }
}

// The frames of the tools without ticks, with the model chosen for the Inspector, so the frames that run to
// the capture find the panels laid out.
[[nodiscard]] core::Result<void> SettleTheTools(CaptureParts& parts) {
    parts.tools->ChooseModelOfViewer();
    for (int frame = 0; frame < kToolsSettlingFrames; ++frame) {
        if (auto framed = CaptureFrame(*parts.viewer, parts.tools.get(), parts.size, kNoTime); !framed) {
            return framed;
        }
    }
    return {};
}

// Runs the frames from the figure that the viewer was asked to open, named `figure`, until what a capture
// draws.
[[nodiscard]] core::Result<void> RunToTheFigureCaptured(CaptureParts& parts, const std::string& figure) {
    if (auto shown = WaitForTheFigure(parts, figure); !shown) {
        return shown;
    }
    if (parts.tools) {
        if (auto settled = SettleTheTools(parts); !settled) {
            return settled;
        }
    }
    return RunTheFramesToTheCapture(*parts.viewer, parts.tools.get(), parts.size);
}

// "drew 3 meshes with 26 triangles".
[[nodiscard]] std::string DrawnCounts(std::uint32_t draws, std::string_view what, std::uint64_t triangles) {
    return "drew " + std::to_string(draws) + " " + std::string(what) + " with " + std::to_string(triangles) +
           " triangles";
}

// Draws the scene of the viewer, with the tools over it when there are, without a window, writes to the log
// what was drawn of `figure`, and reads the image back.
[[nodiscard]] core::Result<core::Image> DrawTheCapture(render::GpuDevice& device, const CaptureParts& parts,
                                                       const std::string& figure, nexum::debug::Logger& log) {
    auto target = render::OffscreenTarget::Create(device, parts.size);
    if (!target) {
        return tl::unexpected(target.error());
    }
    const render::SceneList& scene = parts.viewer->Scene();
    auto drawn = parts.tools ? target->DrawScene(scene, parts.meshes, parts.textures, parts.tools->Overlay())
                             : target->DrawScene(scene, parts.meshes, parts.textures);
    if (!drawn) {
        return tl::unexpected(drawn.error());
    }
    // The model is the scene, and the tools are the overlay over it (P-0047).
    const render::FrameStats stats = target->LastFrameStats();
    std::string line = "the capture of " + figure + " " +
                       DrawnCounts(stats.scene.draws, "meshes", stats.scene.triangles) + ", at tick " +
                       std::to_string(parts.viewer->Ticks().ElapsedTicks()) + " with alpha 0.5";
    if (parts.tools) {
        line += ", and the tools over it " +
                DrawnCounts(stats.overlay.draws, "commands", stats.overlay.triangles);
    }
    log.Info(kViewerCategory, line);
    return target->ReadImage();
}

// The capture of the model of `source`, with the tools and the data of the characters `toolsData`, or without
// the tools when it is null.
[[nodiscard]] core::Result<core::Image> Capture(render::GpuDevice& device, const CaptureSource& source,
                                                const core::Result<characters::CharactersData>* toolsData,
                                                nexum::debug::Logger& log) {
    NEXUM_ASSERT(source.vfs != nullptr);
    auto parts = StartParts(device, *source.vfs, source.textureFolders, toolsData, log);
    if (!parts) {
        return tl::unexpected(parts.error());
    }
    if (auto opened = (*parts)->viewer->Open(source.name); !opened) {
        return tl::unexpected(opened.error());
    }
    const std::string figure = NamedFigure(FigureKind::Model, source.name);
    if (auto ran = RunToTheFigureCaptured(**parts, figure); !ran) {
        return tl::unexpected(ran.error());
    }
    return DrawTheCapture(device, **parts, figure, log);
}

} // namespace

core::Result<void> RunToTheCapture(ModelViewer& viewer) {
    return RunTheFramesToTheCapture(viewer, nullptr, kCaptureSize);
}

core::Result<core::Image> CaptureModel(render::GpuDevice& device, const CaptureSource& source,
                                       nexum::debug::Logger& log) {
    return Capture(device, source, nullptr, log);
}

core::Result<core::Image>
CaptureProofSceneWithTools(render::GpuDevice& device,
                           const core::Result<characters::CharactersData>& characters,
                           nexum::debug::Logger& log) {
    auto source = ProofSceneSource();
    if (!source) {
        return tl::unexpected(source.error());
    }
    return Capture(device, *source, &characters, log);
}

core::Result<core::Image> CaptureProofSceneInParts(render::GpuDevice& device, nexum::debug::Logger& log) {
    auto source = ProofScenePartsSource();
    if (!source) {
        return tl::unexpected(source.error());
    }
    // The textures of each model are looked for in the folders that the data give, and not in those of the
    // viewer.
    auto parts = StartParts(device, *source->vfs, {}, nullptr, log);
    if (!parts) {
        return tl::unexpected(parts.error());
    }
    if (auto opened = (*parts)->viewer->OpenMonster(source->data, source->monster); !opened) {
        return tl::unexpected(opened.error());
    }
    const std::string figure = NamedFigure(FigureKind::Monster, source->data.monsters[source->monster].name);
    if (auto ran = RunToTheFigureCaptured(**parts, figure); !ran) {
        return tl::unexpected(ran.error());
    }
    return DrawTheCapture(device, **parts, figure, log);
}

} // namespace mu::viewer
