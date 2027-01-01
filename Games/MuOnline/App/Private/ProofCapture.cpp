#include "ProofCapture.hpp"

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <utility>

#include "ClientStart.hpp"
#include "MapApp.hpp"
#include "Mu/Characters/CharactersData.hpp"
#include "Mu/Foundation/ProofScene.hpp"
#include "Mu/MapTool/GroundCapture.hpp"
#include "Mu/MapTool/MapCapture.hpp"
#include "Mu/Viewer/ViewerCapture.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Core/Assert.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Platform/FileBytes.hpp"
#include "Nexum/Platform/Png.hpp"
#include "Nexum/Platform/SdlLogRoute.hpp"
#include "Nexum/Render/GpuDevice.hpp"
#include "ToolFiles.hpp"
#include "ViewerApp.hpp"

namespace mu::app {

namespace core = nexum::core;

namespace {

constexpr nexum::debug::LogCategory kClient{"client"};

constexpr int kFailure = 1;

// Writes the image as a PNG to a new file next to `file`, which then takes the place of `file`, so a capture
// that is interrupted never leaves half an image under the name of the capture (the plan of slice 4, "A
// interrupção").
[[nodiscard]] core::Result<void> WriteCapture(const core::Image& image, const std::string& file) {
    auto bytes = nexum::platform::EncodePng(image);
    if (!bytes) {
        return tl::unexpected(bytes.error());
    }
    if (auto written = nexum::platform::ReplaceFileBytes(std::filesystem::path(file), *bytes); !written) {
        return core::MakeError("could not write the PNG file " + file + ": " + written.error().message);
    }
    return {};
}

// Draws a scene on the GPU, without a window.
using SceneDrawing = std::function<core::Result<core::Image>(nexum::render::GpuDevice&)>;

// Starts the video and the GPU, draws the scene and writes it to the file of --capture. The capture path is
// set: the command line refuses --capture without one.
[[nodiscard]] core::Result<void> CaptureToFile(const ClientOptions& options, const SceneDrawing& draw,
                                               nexum::debug::Logger& log) {
    // Declared in this order so they end in the reverse one: the device, the video and then the route of the
    // SDL messages.
    const nexum::platform::SdlLogRoute sdlLog(log);
    auto video = StartVideo(log);
    if (!video) {
        return tl::unexpected(video.error());
    }
    auto device = CreateDevice(*video, options, log);
    if (!device) {
        return tl::unexpected(device.error());
    }
    auto image = draw(*device);
    if (!image) {
        return tl::unexpected(image.error());
    }
    return WriteCapture(*image, *options.capturePath);
}

// The model of --model in the cache, or the proof scene of the viewer without it.
[[nodiscard]] core::Result<viewer::CaptureSource> SourceOfCapture(const ClientOptions& options,
                                                                  nexum::debug::Logger& log) {
    if (!options.model) {
        return viewer::ProofSceneSource();
    }
    auto cache = OpenViewerCache(options, log);
    if (!cache) {
        return tl::unexpected(cache.error());
    }
    return viewer::CaptureSource{
        .vfs = std::move(*cache), .name = *options.model, .textureFolders = options.textureFolders};
}

// Captures the model of `source`, or, without a source, the proof scene of the viewer in parts (--parts) or
// with its tools (--tools), which make their own sources, and show `toolsData`, the data of the characters.
[[nodiscard]] core::Result<void>
CaptureViewerToFile(const ClientOptions& options, const viewer::CaptureSource* source,
                    const core::Result<characters::CharactersData>* toolsData, nexum::debug::Logger& log) {
    NEXUM_ASSERT(source != nullptr || options.parts || toolsData != nullptr);
    const SceneDrawing draw = [&](nexum::render::GpuDevice& device) {
        if (source != nullptr) {
            return viewer::CaptureModel(device, *source, log);
        }
        return options.parts ? viewer::CaptureProofSceneInParts(device, log)
                             : viewer::CaptureProofSceneWithTools(device, *toolsData, log);
    };
    return CaptureToFile(options, draw, log);
}

// What the capture of the viewer draws, for the log.
[[nodiscard]] std::string WhatIsCaptured(const ClientOptions& options) {
    if (options.model) {
        return "the model " + *options.model;
    }
    if (options.parts) {
        return "the proof scene of the model viewer in parts";
    }
    return options.tools ? "the proof scene of the model viewer with its tools"
                         : "the proof scene of the model viewer";
}

} // namespace

int RunProofCapture(const ClientOptions& options, nexum::debug::Logger& log) {
    const SceneDrawing draw = [&log](nexum::render::GpuDevice& device) {
        return foundation::CaptureProofScene(device, log);
    };
    if (auto captured = CaptureToFile(options, draw, log); !captured) {
        log.Error(kClient, "could not capture the proof scene: " + captured.error().message);
        return kFailure;
    }
    log.Info(kClient, "wrote the proof scene to " + *options.capturePath);
    return 0;
}

int RunViewerCapture(const ClientOptions& options, nexum::debug::Logger& log) {
    NEXUM_ASSERT(options.authoring && options.capturePath.has_value());
    const std::string what = WhatIsCaptured(options);
    // The cache is opened, and the model found, before the video starts: a model that is not there ends the
    // client without starting the GPU. The captures in parts and with the tools make their own proof scenes.
    std::optional<viewer::CaptureSource> source;
    if (!options.tools && !options.parts) {
        auto found = SourceOfCapture(options, log);
        if (!found) {
            log.Error(kClient, found.error().message);
            return kFailure;
        }
        source = std::move(*found);
    }
    // The tools read the data of the characters from the folder data next to the program, as the window reads
    // them, before the video starts too (CA-13 of slice 6). Without a cache, their panels say only that none
    // is open, so a file that is missing or refused leaves its reason in the log and the same image.
    std::optional<core::Result<characters::CharactersData>> toolsData;
    if (options.tools) {
        nexum::assets::Vfs data;
        toolsData = ReadDataOfCharacters(data, kViewerTool, log);
    }
    if (auto captured =
            CaptureViewerToFile(options, source ? &*source : nullptr, toolsData ? &*toolsData : nullptr, log);
        !captured) {
        log.Error(kClient, "could not capture " + what + ": " + captured.error().message);
        return kFailure;
    }
    log.Info(kClient, "wrote " + what + " to " + *options.capturePath);
    return 0;
}

int RunMapCapture(const ClientOptions& options, nexum::debug::Logger& log) {
    NEXUM_ASSERT(options.map && options.capturePath.has_value());
    std::unique_ptr<nexum::assets::Vfs> cache;
    if (options.cachePath) {
        auto opened = OpenToolCache(options, kMapTool, log);
        if (!opened) {
            log.Error(kClient, opened.error().message);
            return kFailure;
        }
        cache = std::move(*opened);
    }
    std::string what = "the proof scene of the map tool";
    SceneDrawing draw = [&log](nexum::render::GpuDevice& device) {
        return maptool::CaptureMapProofScene(device, maptool::MapProofCenter::GroundAndMap, log);
    };
    if (cache) {
        what = "the ground of the first map of the cache";
        draw = [&](nexum::render::GpuDevice& device) {
            return maptool::CaptureGround(device, *cache, options.at, log);
        };
    } else if (options.ground) {
        what = "the proof scene of the ground";
        draw = [&log](nexum::render::GpuDevice& device) {
            return maptool::CaptureGroundProofScene(device, log);
        };
    }
    if (auto captured = CaptureToFile(options, draw, log); !captured) {
        log.Error(kClient, "could not capture " + what + ": " + captured.error().message);
        return kFailure;
    }
    log.Info(kClient, "wrote " + what + " to " + *options.capturePath);
    return 0;
}

} // namespace mu::app
