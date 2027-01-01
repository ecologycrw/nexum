#include "Nexum/Render/WindowTarget.hpp"

#include <algorithm>
#include <chrono>
#include <optional>
#include <utility>

#include <SDL3/SDL.h>

#include "DrawRecording.hpp"
#include "GpuColor.hpp"
#include "GpuDeviceAccess.hpp"
#include "OverlayPass.hpp"
#include "ScenePass.hpp"
#include "SceneStores.hpp"

namespace nexum::render {

namespace {

// Gets the image of the window, lets `record` draw into it, and shows it. When the window has nothing to show
// into, as when it is minimized, nothing is drawn. The commands are submitted even when `record` fails,
// because SDL forbids cancelling commands that hold the image of a window. `waited` gets how long the image
// took to come. `record` is a template parameter, not a std::function, so a frame asks for no memory
// (INV-13).
template <typename Record>
[[nodiscard]] core::Result<FrameOutcome> PresentFrame(SDL_GPUDevice* device, SDL_Window* window,
                                                      std::chrono::nanoseconds& waited, Record record) {
    SDL_GPUCommandBuffer* const commands = SDL_AcquireGPUCommandBuffer(device);
    if (commands == nullptr) {
        return tl::unexpected(SdlFailure("could not start the GPU commands"));
    }
    SDL_GPUTexture* screen = nullptr;
    Uint32 width = 0;
    Uint32 height = 0;
    // The monotonic clock of SDL (INV-05).
    const Uint64 asked = SDL_GetTicksNS();
    const bool acquired = SDL_WaitAndAcquireGPUSwapchainTexture(commands, window, &screen, &width, &height);
    waited = std::chrono::nanoseconds{SDL_GetTicksNS() - asked};
    if (!acquired) {
        const core::Error error = SdlFailure("could not get the window's image");
        SDL_CancelGPUCommandBuffer(commands);
        return tl::unexpected(error);
    }
    if (screen == nullptr) {
        // With no image, submitting only releases the commands.
        if (!SDL_SubmitGPUCommandBuffer(commands)) {
            return tl::unexpected(SdlFailure("could not submit the frame"));
        }
        return FrameOutcome::Skipped;
    }
    const core::Result<void> recorded =
        record(commands, screen, TextureSize{.width = width, .height = height});
    // Submitting also presents the image.
    const bool submitted = SDL_SubmitGPUCommandBuffer(commands);
    if (!recorded) {
        return tl::unexpected(recorded.error());
    }
    if (!submitted) {
        return tl::unexpected(SdlFailure("could not submit the frame"));
    }
    return FrameOutcome::Shown;
}

} // namespace

struct WindowTarget::State {
    // Neither is owned: the device and the window outlive the target.
    SDL_GPUDevice* device = nullptr;
    SDL_Window* window = nullptr;
    // Made by the first scene, in the format of the image of the window.
    std::optional<ScenePass> scene;
    // Made by the first frame with an overlay that has commands, in the same format.
    std::optional<OverlayPass> overlay;
    // What the last frame sent to the window asked of the GPU.
    FrameStats lastFrame;
    // How long the last frame waited for its image.
    std::chrono::nanoseconds lastWait{0};

    State() = default;
    State(const State&) = delete;
    State& operator=(const State&) = delete;
    State(State&&) = delete;
    State& operator=(State&&) = delete;
    ~State() {
        if (device != nullptr && window != nullptr) {
            SDL_ReleaseWindowFromGPUDevice(device, window);
        }
    }

    // The format of the image of the window.
    [[nodiscard]] core::Result<SDL_GPUTextureFormat> ImageFormat() const {
        const SDL_GPUTextureFormat format = SDL_GetGPUSwapchainTextureFormat(device, window);
        if (format == SDL_GPU_TEXTUREFORMAT_INVALID) {
            return tl::unexpected(SdlFailure("could not get the format of the window's image"));
        }
        return format;
    }

    // What the scenes need, made by the first one with the size the window has then, and the pipelines that
    // this list needs.
    [[nodiscard]] core::Result<ScenePass*> PrepareScene(const SceneList& list) {
        if (!scene) {
            const auto format = ImageFormat();
            if (!format) {
                return tl::unexpected(format.error());
            }
            int width = 0;
            int height = 0;
            if (!SDL_GetWindowSizeInPixels(window, &width, &height)) {
                return tl::unexpected(SdlFailure("could not get the size of the window"));
            }
            // A minimized window may give 0: FitDepth gives the depth its size once the window has an image.
            const TextureSize size{.width = static_cast<Uint32>(std::max(width, 1)),
                                   .height = static_cast<Uint32>(std::max(height, 1))};
            auto made = ScenePass::Create(device, *format, size);
            if (!made) {
                return tl::unexpected(made.error());
            }
            scene.emplace(std::move(*made));
        }
        if (auto prepared = scene->Prepare(list); !prepared) {
            return tl::unexpected(prepared.error());
        }
        return &*scene;
    }

    // What the overlays need, made by the first one with commands; nothing for a frame without them.
    [[nodiscard]] core::Result<const OverlayPass*> PrepareOverlay(const OverlayList* list) {
        if (!HasCommands(list)) {
            return static_cast<const OverlayPass*>(nullptr);
        }
        if (!overlay) {
            const auto format = ImageFormat();
            if (!format) {
                return tl::unexpected(format.error());
            }
            auto made = OverlayPass::Create(device, *format);
            if (!made) {
                return tl::unexpected(made.error());
            }
            overlay.emplace(std::move(*made));
        }
        return &*overlay;
    }

    // A frame of 3D, and the overlay over it when it has commands: nothing is drawn when one of them is
    // refused.
    [[nodiscard]] core::Result<FrameOutcome> PresentScene(const SceneList& list, const SceneStores& stores,
                                                          const OverlayList* overlayList) {
        if (auto valid = CheckScene(device, list, stores); !valid) {
            return tl::unexpected(valid.error());
        }
        if (auto valid = CheckOverlay(overlayList, stores.textures); !valid) {
            return tl::unexpected(valid.error());
        }
        const auto preparedScene = PrepareScene(list);
        if (!preparedScene) {
            return tl::unexpected(preparedScene.error());
        }
        const auto preparedOverlay = PrepareOverlay(overlayList);
        if (!preparedOverlay) {
            return tl::unexpected(preparedOverlay.error());
        }
        ScenePass& scenePass = **preparedScene;
        const OverlayPass* const overlayPass = *preparedOverlay;
        FrameStats stats;
        auto outcome = PresentFrame(device, window, lastWait,
                                    [&](SDL_GPUCommandBuffer* commands, SDL_GPUTexture* screen,
                                        TextureSize size) -> core::Result<void> {
                                        if (auto fitted = scenePass.FitDepth(size); !fitted) {
                                            return fitted;
                                        }
                                        const auto drawn = scenePass.Record(commands, screen, list, stores);
                                        if (!drawn) {
                                            return tl::unexpected(drawn.error());
                                        }
                                        stats = *drawn;
                                        if (overlayPass == nullptr) {
                                            return {};
                                        }
                                        const auto over = overlayPass->Record(commands, screen, size,
                                                                              *overlayList, stores.textures);
                                        if (!over) {
                                            return tl::unexpected(over.error());
                                        }
                                        stats.overlay = *over;
                                        return {};
                                    });
        return Keep(std::move(outcome), stats);
    }

    // Keeps what a frame that was not refused asked of the GPU: nothing when the window skipped it.
    [[nodiscard]] core::Result<FrameOutcome> Keep(core::Result<FrameOutcome> outcome,
                                                  const FrameStats& stats) {
        if (outcome) {
            lastFrame = *outcome == FrameOutcome::Shown ? stats : FrameStats{};
        }
        return outcome;
    }
};

core::Result<WindowTarget> WindowTarget::Claim(GpuDevice& device, const platform::Window& window) {
    auto state = std::make_unique<State>();
    SDL_GPUDevice* const native = GpuDeviceAccess::Native(device);
    // The window handle is an SDL window: Engine/Platform and this module are the two owners of SDL (INV-10).
    SDL_Window* const sdlWindow = static_cast<SDL_Window*>(window.Native().handle);
    if (!SDL_ClaimWindowForGPUDevice(native, sdlWindow)) {
        return tl::unexpected(SdlFailure("could not connect the window to the GPU"));
    }
    state->device = native;
    state->window = sdlWindow;
    return WindowTarget(std::move(state));
}

WindowTarget::WindowTarget(std::unique_ptr<State> state) noexcept : m_state(std::move(state)) {}

WindowTarget::WindowTarget(WindowTarget&& other) noexcept = default;

WindowTarget& WindowTarget::operator=(WindowTarget&& other) noexcept = default;

WindowTarget::~WindowTarget() = default;

FrameStats WindowTarget::LastFrameStats() const noexcept {
    return m_state->lastFrame;
}

std::chrono::nanoseconds WindowTarget::LastScreenWait() const noexcept {
    return m_state->lastWait;
}

TextureSize WindowTarget::SceneSize() const noexcept {
    return m_state->scene ? m_state->scene->Size() : TextureSize{};
}

core::Result<FrameOutcome> WindowTarget::PresentClear(core::Rgba8 color) {
    return m_state->Keep(
        PresentFrame(m_state->device, m_state->window, m_state->lastWait,
                     [color](SDL_GPUCommandBuffer* commands, SDL_GPUTexture* screen, TextureSize /*size*/) {
                         return RecordClear(commands, screen, color);
                     }),
        FrameStats{});
}

core::Result<FrameOutcome> WindowTarget::Present(const DrawList& list, const TextureStore& store) {
    if (auto valid = CheckDrawList(m_state->device, list, store); !valid) {
        return tl::unexpected(valid.error());
    }
    return m_state->Keep(PresentFrame(m_state->device, m_state->window, m_state->lastWait,
                                      [&list, &store](SDL_GPUCommandBuffer* commands, SDL_GPUTexture* screen,
                                                      TextureSize size) {
                                          return RecordDrawList(commands, screen, size, list, store);
                                      }),
                         FrameStats{});
}

core::Result<FrameOutcome> WindowTarget::PresentScene(const SceneList& list, const MeshStore& meshes,
                                                      const TextureStore& textures) {
    return m_state->PresentScene(
        list, SceneStores{.meshes = meshes, .textures = textures, .grounds = nullptr}, nullptr);
}

core::Result<FrameOutcome> WindowTarget::PresentScene(const SceneList& list, const MeshStore& meshes,
                                                      const TextureStore& textures,
                                                      const OverlayList& overlay) {
    return m_state->PresentScene(
        list, SceneStores{.meshes = meshes, .textures = textures, .grounds = nullptr}, &overlay);
}

core::Result<FrameOutcome> WindowTarget::PresentScene(const SceneList& list, const MeshStore& meshes,
                                                      const TextureStore& textures,
                                                      const GroundStore& grounds) {
    return m_state->PresentScene(
        list, SceneStores{.meshes = meshes, .textures = textures, .grounds = &grounds}, nullptr);
}

core::Result<FrameOutcome> WindowTarget::PresentScene(const SceneList& list, const MeshStore& meshes,
                                                      const TextureStore& textures,
                                                      const GroundStore& grounds,
                                                      const OverlayList& overlay) {
    return m_state->PresentScene(
        list, SceneStores{.meshes = meshes, .textures = textures, .grounds = &grounds}, &overlay);
}

} // namespace nexum::render
