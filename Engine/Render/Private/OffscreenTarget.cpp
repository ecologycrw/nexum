#include "Nexum/Render/OffscreenTarget.hpp"

#include <array>
#include <cstddef>
#include <cstring>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <SDL3/SDL.h>

#include "DrawRecording.hpp"
#include "GpuColor.hpp"
#include "GpuDeviceAccess.hpp"
#include "GpuResources.hpp"
#include "OverlayPass.hpp"
#include "ScenePass.hpp"
#include "SceneStores.hpp"

namespace nexum::render {

namespace {

constexpr SDL_GPUTextureFormat kColorFormat = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
constexpr std::uint32_t kBytesPerPixel = 4;
static_assert(sizeof(core::Rgba8) == kBytesPerPixel);

[[nodiscard]] std::uint32_t ByteCount(TargetSize size) noexcept {
    return size.width * size.height * kBytesPerPixel;
}

[[nodiscard]] core::Result<void> CheckSize(TargetSize size) {
    if (size.width == 0 || size.height == 0 || size.width > OffscreenTarget::kMaxSide ||
        size.height > OffscreenTarget::kMaxSide) {
        return core::MakeError("an offscreen target must be between 1 and " +
                               std::to_string(OffscreenTarget::kMaxSide) + " pixels on each side, not " +
                               std::to_string(size.width) + "x" + std::to_string(size.height));
    }
    return {};
}

[[nodiscard]] core::Result<GpuTexturePointer> CreateColorTexture(SDL_GPUDevice* device, TargetSize size) {
    SDL_GPUTextureCreateInfo info{};
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = kColorFormat;
    info.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
    info.width = size.width;
    info.height = size.height;
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    info.sample_count = SDL_GPU_SAMPLECOUNT_1;
    GpuTexturePointer texture(SDL_CreateGPUTexture(device, &info), ReleaseGpuTexture{device});
    if (!texture) {
        return tl::unexpected(SdlFailure("could not create the offscreen texture"));
    }
    return texture;
}

[[nodiscard]] core::Result<GpuTransferBufferPointer> CreateDownloadBuffer(SDL_GPUDevice* device,
                                                                          TargetSize size) {
    SDL_GPUTransferBufferCreateInfo info{};
    info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
    info.size = ByteCount(size);
    GpuTransferBufferPointer buffer(SDL_CreateGPUTransferBuffer(device, &info),
                                    ReleaseGpuTransferBuffer{device});
    if (!buffer) {
        return tl::unexpected(SdlFailure("could not create the download buffer"));
    }
    return buffer;
}

// The bytes of a pixel of kColorFormat are the ones of Rgba8, so they are copied at once, as the uploads do.
[[nodiscard]] std::vector<core::Rgba8> ToPixels(const void* bytes, TargetSize size) {
    std::vector<core::Rgba8> pixels(static_cast<std::size_t>(size.width) * size.height);
    std::memcpy(pixels.data(), bytes, ByteCount(size));
    return pixels;
}

// Blocks until the GPU has run the commands of the fence, then lets the fence go. Without a fence there is
// nothing to wait for.
[[nodiscard]] core::Result<void> WaitAndRelease(SDL_GPUDevice* device, GpuFencePointer& fence) {
    if (!fence) {
        return {};
    }
    SDL_GPUFence* const native = fence.get();
    const bool finished = SDL_WaitForGPUFences(device, true, &native, 1);
    fence.reset();
    if (!finished) {
        return tl::unexpected(SdlFailure("could not wait for the GPU"));
    }
    return {};
}

// Submits the commands and blocks until the GPU has run them.
[[nodiscard]] core::Result<void> SubmitAndWait(SDL_GPUDevice* device, SDL_GPUCommandBuffer* commands) {
    GpuFencePointer fence(SDL_SubmitGPUCommandBufferAndAcquireFence(commands), ReleaseGpuFence{device});
    if (!fence) {
        return tl::unexpected(SdlFailure("could not submit the GPU commands"));
    }
    return WaitAndRelease(device, fence);
}

} // namespace

struct OffscreenTarget::State {
    SDL_GPUDevice* device = nullptr; // Not owned: the device outlives the target.
    TargetSize size;
    GpuTexturePointer texture;
    GpuTransferBufferPointer download;
    // The fences of the last frames sent to the GPU, used in turn: the slot of the next frame holds the fence
    // of the oldest one.
    std::array<GpuFencePointer, kFramesInFlight> inFlight;
    std::size_t nextFrame = 0;
    // Made by the first scene.
    std::optional<ScenePass> scene;
    // Made by the first frame with an overlay that has commands.
    std::optional<OverlayPass> overlay;
    // What the last frame sent to the GPU asked of it.
    FrameStats lastFrame;

    // Waits for the GPU to finish the oldest frame, if it was sent kFramesInFlight frames ago.
    [[nodiscard]] core::Result<void> WaitForTurn() { return WaitAndRelease(device, inFlight[nextFrame]); }

    // What the scenes need, made by the first one, with the pipelines that this list needs.
    [[nodiscard]] core::Result<const ScenePass*> PrepareScene(const SceneList& list) {
        if (!scene) {
            auto made = ScenePass::Create(device, kColorFormat,
                                          TextureSize{.width = size.width, .height = size.height});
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
            auto made = OverlayPass::Create(device, kColorFormat);
            if (!made) {
                return tl::unexpected(made.error());
            }
            overlay.emplace(std::move(*made));
        }
        return &*overlay;
    }

    // A frame of 3D, and the overlay over it when it has commands: nothing is drawn when one of them is
    // refused.
    [[nodiscard]] core::Result<void> DrawScene(const SceneList& list, const SceneStores& stores,
                                               const OverlayList* overlayList) {
        if (auto valid = CheckScene(device, list, stores); !valid) {
            return valid;
        }
        if (auto valid = CheckOverlay(overlayList, stores.textures); !valid) {
            return valid;
        }
        const auto scenePass = PrepareScene(list);
        if (!scenePass) {
            return tl::unexpected(scenePass.error());
        }
        const auto overlayPass = PrepareOverlay(overlayList);
        if (!overlayPass) {
            return tl::unexpected(overlayPass.error());
        }
        if (auto turn = WaitForTurn(); !turn) {
            return turn;
        }
        SDL_GPUCommandBuffer* const commands = SDL_AcquireGPUCommandBuffer(device);
        if (commands == nullptr) {
            return tl::unexpected(SdlFailure("could not start the GPU commands"));
        }
        FrameStats stats;
        auto drawn = (*scenePass)->Record(commands, texture.get(), list, stores);
        if (drawn) {
            stats = *drawn;
        }
        if (drawn && *overlayPass != nullptr) {
            const auto over =
                (*overlayPass)
                    ->Record(commands, texture.get(), TextureSize{.width = size.width, .height = size.height},
                             *overlayList, stores.textures);
            if (over) {
                stats.overlay = *over;
            } else {
                drawn = tl::unexpected(over.error());
            }
        }
        if (!drawn) {
            SDL_CancelGPUCommandBuffer(commands);
            return tl::unexpected(drawn.error());
        }
        return SubmitFrame(commands, "could not submit the scene", stats);
    }

    // Sends the commands of a frame to the GPU, keeps their fence for the frame that comes kFramesInFlight
    // frames later, and keeps what the frame asked of the GPU.
    [[nodiscard]] core::Result<void> SubmitFrame(SDL_GPUCommandBuffer* commands, const char* failure,
                                                 const FrameStats& stats) {
        GpuFencePointer fence(SDL_SubmitGPUCommandBufferAndAcquireFence(commands), ReleaseGpuFence{device});
        if (!fence) {
            return tl::unexpected(SdlFailure(failure));
        }
        inFlight[nextFrame] = std::move(fence);
        nextFrame = (nextFrame + 1) % kFramesInFlight;
        lastFrame = stats;
        return {};
    }
};

core::Result<OffscreenTarget> OffscreenTarget::Create(GpuDevice& device, TargetSize size) {
    if (auto valid = CheckSize(size); !valid) {
        return tl::unexpected(valid.error());
    }
    SDL_GPUDevice* const native = GpuDeviceAccess::Native(device);
    auto texture = CreateColorTexture(native, size);
    if (!texture) {
        return tl::unexpected(texture.error());
    }
    auto download = CreateDownloadBuffer(native, size);
    if (!download) {
        return tl::unexpected(download.error());
    }
    auto state = std::make_unique<State>();
    state->device = native;
    state->size = size;
    state->texture = std::move(*texture);
    state->download = std::move(*download);
    return OffscreenTarget(std::move(state));
}

OffscreenTarget::OffscreenTarget(std::unique_ptr<State> state) noexcept : m_state(std::move(state)) {}

OffscreenTarget::OffscreenTarget(OffscreenTarget&& other) noexcept = default;

OffscreenTarget& OffscreenTarget::operator=(OffscreenTarget&& other) noexcept = default;

OffscreenTarget::~OffscreenTarget() = default;

TargetSize OffscreenTarget::Size() const noexcept {
    return m_state->size;
}

FrameStats OffscreenTarget::LastFrameStats() const noexcept {
    return m_state->lastFrame;
}

core::Result<void> OffscreenTarget::Clear(core::Rgba8 color) {
    if (auto turn = m_state->WaitForTurn(); !turn) {
        return turn;
    }
    SDL_GPUCommandBuffer* const commands = SDL_AcquireGPUCommandBuffer(m_state->device);
    if (commands == nullptr) {
        return tl::unexpected(SdlFailure("could not start the GPU commands"));
    }
    if (auto cleared = RecordClear(commands, m_state->texture.get(), color); !cleared) {
        SDL_CancelGPUCommandBuffer(commands);
        return cleared;
    }
    return m_state->SubmitFrame(commands, "could not submit the clear", FrameStats{});
}

core::Result<void> OffscreenTarget::Draw(const DrawList& list, const TextureStore& store) {
    if (auto valid = CheckDrawList(m_state->device, list, store); !valid) {
        return valid;
    }
    if (auto turn = m_state->WaitForTurn(); !turn) {
        return turn;
    }
    SDL_GPUCommandBuffer* const commands = SDL_AcquireGPUCommandBuffer(m_state->device);
    if (commands == nullptr) {
        return tl::unexpected(SdlFailure("could not start the GPU commands"));
    }
    const TextureSize size{.width = m_state->size.width, .height = m_state->size.height};
    if (auto drawn = RecordDrawList(commands, m_state->texture.get(), size, list, store); !drawn) {
        SDL_CancelGPUCommandBuffer(commands);
        return drawn;
    }
    return m_state->SubmitFrame(commands, "could not submit the frame", FrameStats{});
}

core::Result<void> OffscreenTarget::DrawScene(const SceneList& list, const MeshStore& meshes,
                                              const TextureStore& textures) {
    return m_state->DrawScene(list, SceneStores{.meshes = meshes, .textures = textures, .grounds = nullptr},
                              nullptr);
}

core::Result<void> OffscreenTarget::DrawScene(const SceneList& list, const MeshStore& meshes,
                                              const TextureStore& textures, const OverlayList& overlay) {
    return m_state->DrawScene(list, SceneStores{.meshes = meshes, .textures = textures, .grounds = nullptr},
                              &overlay);
}

core::Result<void> OffscreenTarget::DrawScene(const SceneList& list, const MeshStore& meshes,
                                              const TextureStore& textures, const GroundStore& grounds) {
    return m_state->DrawScene(list, SceneStores{.meshes = meshes, .textures = textures, .grounds = &grounds},
                              nullptr);
}

core::Result<void> OffscreenTarget::DrawScene(const SceneList& list, const MeshStore& meshes,
                                              const TextureStore& textures, const GroundStore& grounds,
                                              const OverlayList& overlay) {
    return m_state->DrawScene(list, SceneStores{.meshes = meshes, .textures = textures, .grounds = &grounds},
                              &overlay);
}

core::Result<core::Image> OffscreenTarget::ReadImage() {
    SDL_GPUCommandBuffer* const commands = SDL_AcquireGPUCommandBuffer(m_state->device);
    if (commands == nullptr) {
        return tl::unexpected(SdlFailure("could not start the GPU commands"));
    }
    SDL_GPUCopyPass* const copy = SDL_BeginGPUCopyPass(commands);
    if (copy == nullptr) {
        const core::Error error = SdlFailure("could not start the copy");
        SDL_CancelGPUCommandBuffer(commands);
        return tl::unexpected(error);
    }
    SDL_GPUTextureRegion source{};
    source.texture = m_state->texture.get();
    source.w = m_state->size.width;
    source.h = m_state->size.height;
    source.d = 1;
    SDL_GPUTextureTransferInfo destination{};
    destination.transfer_buffer = m_state->download.get();
    SDL_DownloadFromGPUTexture(copy, &source, &destination);
    SDL_EndGPUCopyPass(copy);
    if (auto done = SubmitAndWait(m_state->device, commands); !done) {
        return tl::unexpected(done.error());
    }

    const void* const mapped = SDL_MapGPUTransferBuffer(m_state->device, m_state->download.get(), false);
    if (mapped == nullptr) {
        return tl::unexpected(SdlFailure("could not read the download buffer"));
    }
    std::vector<core::Rgba8> pixels = ToPixels(mapped, m_state->size);
    SDL_UnmapGPUTransferBuffer(m_state->device, m_state->download.get());
    return core::Image::FromPixels(m_state->size.width, m_state->size.height, std::move(pixels));
}

} // namespace nexum::render
