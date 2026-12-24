#include <cstddef>
#include <cstdio>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "ClientSession.hpp"
#include "FoundationApp.hpp"
#include "Mu/App/ClientOptions.hpp"
#include "Mu/ModuleIdentity.hpp"
#include "Mu/Online/NetworkTransport.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Debug/TerminalLogSink.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Platform/FailureReports.hpp"

#if NEXUM_AUTHORING_ENABLED
#include "MapApp.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "ProofCapture.hpp"
#include "RecordingTools.hpp"
#include "ToolFiles.hpp"
#include "ViewerApp.hpp"
#endif

namespace {

#if NEXUM_AUTHORING_ENABLED
constexpr mu::BuildKind kBuildKind = mu::BuildKind::Development;
constexpr nexum::debug::LogCategory kClient{"client"};
#else
constexpr mu::BuildKind kBuildKind = mu::BuildKind::Player;
#endif

// The exit code of a command line that cannot be read.
constexpr int kUsageError = 2;
// The exit code of a password that cannot be read or used.
constexpr int kPasswordError = 1;
#if NEXUM_AUTHORING_ENABLED
// The exit code of a recording that cannot be read, or whose file cannot be written.
constexpr int kRecordingError = 1;
// The exit code of a cache that cannot be opened, or that does not have the model.
constexpr int kCacheError = 1;
#endif

// Makes the program that shows the session, or that has none, inside the platform.
using MakeProgram =
    std::function<nexum::core::Result<std::unique_ptr<nexum::platform::Application>>(mu::app::ClientSession)>;

// Runs a program with the session that the command line asks for, and gives the exit code. The recording to
// play is read, and the file of a new one started, before the password, the connection and the window (CA-04
// and CA-08 of slice 2). The password is read before the window opens, and never comes from the command line
// (CA-12 of slice 1).
[[nodiscard]] int RunWithSession(int argc, char* argv[], const mu::app::ClientOptions& options,
                                 nexum::debug::Logger& log, const MakeProgram& make) {
#if NEXUM_AUTHORING_ENABLED
    auto recordingTools = mu::app::RecordingTools::Prepare(options, log);
    if (!recordingTools) {
        log.Error(kClient, recordingTools.error().message);
        return kRecordingError;
    }
    mu::app::RecordingTools* const tools = &*recordingTools;
#else
    mu::app::RecordingTools* const tools = nullptr;
#endif

    auto session = mu::app::ReadSessionOptions(options);
    if (!session) {
        const std::string message = "MuClient: " + session.error().message + "\n";
        std::fputs(message.c_str(), stderr);
#if NEXUM_AUTHORING_ENABLED
        // The file of the recording already has its header: it ends as a session that failed, still valid.
        return tools->WriteRecording(kPasswordError);
#else
        return kPasswordError;
#endif
    }
    const int exitCode = nexum::platform::RunApplication(
        argc, argv,
        [&](std::span<const std::string_view> /*arguments*/) {
            auto parts = mu::app::MakeOnlineParts(
                options, std::move(*session), std::make_unique<mu::online::NetworkTransport>(), tools, log);
            return make(mu::app::ClientSession(std::move(parts), tools, log));
        },
        log);
#if NEXUM_AUTHORING_ENABLED
    // After the last frame, outside the frames (INV-06).
    return tools->WriteRecording(exitCode);
#else
    return exitCode;
#endif
}

#if NEXUM_AUTHORING_ENABLED
// The tool of --authoring: the map tool with --map, with the session of the command line, and the model
// viewer without it. The cache is opened before anything else: one that cannot be opened, or that does not
// have the model of --model, ends the client without a window (the plan of slice 4, "O visualizador"), and
// without a question of the password and without touching the file of --record.
[[nodiscard]] int RunAuthoring(int argc, char* argv[], const mu::app::ClientOptions& options,
                               nexum::debug::Logger& log) {
    auto cache = options.map ? mu::app::OpenToolCache(options, mu::app::kMapTool, log)
                             : mu::app::OpenViewerCache(options, log);
    if (!cache) {
        log.Error(kClient, cache.error().message);
        return kCacheError;
    }
    if (options.map) {
        return RunWithSession(argc, argv, options, log, [&](mu::app::ClientSession session) {
            return mu::app::MapApp::Create(options, std::move(*cache), std::move(session), log);
        });
    }
    return nexum::platform::RunApplication(
        argc, argv,
        [&](std::span<const std::string_view> /*arguments*/) {
            return mu::app::ViewerApp::Create(options, std::move(*cache), log);
        },
        log);
}
#endif

} // namespace

int main(int argc, char* argv[]) {
    nexum::platform::WriteFailuresAsTextWhenAsked();
    const std::span<char*> given(argv, static_cast<std::size_t>(argc));
    const std::vector<std::string_view> arguments(given.begin(), given.end());
    const auto options = mu::app::ParseClientOptions(arguments, kBuildKind);
    if (!options) {
        const std::string message =
            "MuClient: " + options.error().message + "\n" + std::string(mu::app::ClientUsage(kBuildKind));
        std::fputs(message.c_str(), stderr);
        return kUsageError;
    }
    if (options->showVersion) {
        std::puts(mu::DescribeBuild(kBuildKind).c_str());
        return 0;
    }

    nexum::debug::TerminalLogSink terminal;
    nexum::debug::Logger log(terminal);
#if NEXUM_AUTHORING_ENABLED
    // The capture draws without a window, so it does not go through the main callbacks of the platform.
    if (options->capturePath) {
        if (options->map) {
            return mu::app::RunMapCapture(*options, log);
        }
        return options->authoring ? mu::app::RunViewerCapture(*options, log)
                                  : mu::app::RunProofCapture(*options, log);
    }
    if (options->authoring) {
        return RunAuthoring(argc, argv, *options, log);
    }
#endif
    return RunWithSession(argc, argv, *options, log, [&](mu::app::ClientSession session) {
        return mu::app::FoundationApp::Create(*options, std::move(session), log);
    });
}
