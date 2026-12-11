#include "ProofCapture.hpp"

#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

#include "ClientStart.hpp"
#include "Mu/Foundation/ProofScene.hpp"
#include "Mu/Viewer/ViewerCapture.hpp"
#include "Nexum/Core/Assert.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Platform/FileBytes.hpp"
#include "Nexum/Platform/Png.hpp"
#include "Nexum/Platform/SdlLogRoute.hpp"
#include "ViewerApp.hpp"

namespace mu::app {

namespace core = nexum::core;

namespace {

constexpr nexum::debug::LogCategory kClient{"client"};

constexpr int kFailure = 1;

// The ending of the file a capture is written to before it takes the place of the capture.
constexpr std::string_view kPartialEnding = ".part";

// Writes the image as a PNG to a file next to `file`, and then puts it in the place of `file`, so a capture
// that is interrupted never leaves half an image under the name of the capture (the plan of slice 4, "A
// interrupção").
[[nodiscard]] core::Result<void> WriteCapture(const core::Image& image, const std::string& file) {
    auto bytes = nexum::platform::EncodePng(image);
    if (!bytes) {
        return tl::unexpected(bytes.error());
    }
    const std::filesystem::path path(file);
    std::filesystem::path partial = path;
    partial += kPartialEnding;
    if (auto written = nexum::platform::WriteFileBytes(partial, *bytes); !written) {
        std::error_code ignored;
        std::filesystem::remove(partial, ignored);
        return core::MakeError("could not write the PNG file " + file + ": " + written.error().message);
    }
    std::error_code error;
    std::filesystem::rename(partial, path, error);
    if (error) {
        std::error_code ignored;
        std::filesystem::remove(partial, ignored);
        return core::MakeError("could not put the PNG file " + file + " in its place: " + error.message());
    }
    return {};
}

// The capture path is set: the command line refuses --capture without one.
[[nodiscard]] core::Result<void> CaptureToFile(const ClientOptions& options, nexum::debug::Logger& log) {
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
    auto image = foundation::CaptureProofScene(*device, log);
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
    return viewer::CaptureSource{.vfs = std::move(cache->vfs),
                                 .modelPath = std::move(cache->modelPath),
                                 .name = *options.model,
                                 .textureFolders = std::move(cache->textureFolders)};
}

[[nodiscard]] core::Result<void> CaptureViewerToFile(const ClientOptions& options,
                                                     const viewer::CaptureSource& source,
                                                     nexum::debug::Logger& log) {
    // Declared in this order so they end in the reverse one, as in CaptureToFile.
    const nexum::platform::SdlLogRoute sdlLog(log);
    auto video = StartVideo(log);
    if (!video) {
        return tl::unexpected(video.error());
    }
    auto device = CreateDevice(*video, options, log);
    if (!device) {
        return tl::unexpected(device.error());
    }
    auto image = viewer::CaptureModel(*device, source, log);
    if (!image) {
        return tl::unexpected(image.error());
    }
    return WriteCapture(*image, *options.capturePath);
}

} // namespace

int RunProofCapture(const ClientOptions& options, nexum::debug::Logger& log) {
    if (auto captured = CaptureToFile(options, log); !captured) {
        log.Error(kClient, "could not capture the proof scene: " + captured.error().message);
        return kFailure;
    }
    log.Info(kClient, "wrote the proof scene to " + *options.capturePath);
    return 0;
}

int RunViewerCapture(const ClientOptions& options, nexum::debug::Logger& log) {
    NEXUM_ASSERT(options.authoring && options.capturePath.has_value());
    const std::string what =
        options.model ? "the model " + *options.model : std::string("the proof scene of the model viewer");
    // The cache is opened, and the model found, before the video starts: a model that is not there ends the
    // client without starting the GPU.
    auto source = SourceOfCapture(options, log);
    if (!source) {
        log.Error(kClient, source.error().message);
        return kFailure;
    }
    if (auto captured = CaptureViewerToFile(options, *source, log); !captured) {
        log.Error(kClient, "could not capture " + what + ": " + captured.error().message);
        return kFailure;
    }
    log.Info(kClient, "wrote " + what + " to " + *options.capturePath);
    return 0;
}

} // namespace mu::app
