#pragma once

#include <memory>

#include <SDL3/SDL.h>

namespace nexum::render {

// Owners of GPU objects, released through the device that created them. SDL frees each object only after the
// GPU has finished the commands that use it.
struct ReleaseGpuTexture {
    SDL_GPUDevice* device = nullptr;
    void operator()(SDL_GPUTexture* texture) const noexcept { SDL_ReleaseGPUTexture(device, texture); }
};

struct ReleaseGpuTransferBuffer {
    SDL_GPUDevice* device = nullptr;
    void operator()(SDL_GPUTransferBuffer* buffer) const noexcept {
        SDL_ReleaseGPUTransferBuffer(device, buffer);
    }
};

struct ReleaseGpuFence {
    SDL_GPUDevice* device = nullptr;
    void operator()(SDL_GPUFence* fence) const noexcept { SDL_ReleaseGPUFence(device, fence); }
};

struct ReleaseGpuBuffer {
    SDL_GPUDevice* device = nullptr;
    void operator()(SDL_GPUBuffer* buffer) const noexcept { SDL_ReleaseGPUBuffer(device, buffer); }
};

struct ReleaseGpuSampler {
    SDL_GPUDevice* device = nullptr;
    void operator()(SDL_GPUSampler* sampler) const noexcept { SDL_ReleaseGPUSampler(device, sampler); }
};

struct ReleaseGpuShader {
    SDL_GPUDevice* device = nullptr;
    void operator()(SDL_GPUShader* shader) const noexcept { SDL_ReleaseGPUShader(device, shader); }
};

struct ReleaseGpuGraphicsPipeline {
    SDL_GPUDevice* device = nullptr;
    void operator()(SDL_GPUGraphicsPipeline* pipeline) const noexcept {
        SDL_ReleaseGPUGraphicsPipeline(device, pipeline);
    }
};

using GpuTexturePointer = std::unique_ptr<SDL_GPUTexture, ReleaseGpuTexture>;
using GpuTransferBufferPointer = std::unique_ptr<SDL_GPUTransferBuffer, ReleaseGpuTransferBuffer>;
using GpuFencePointer = std::unique_ptr<SDL_GPUFence, ReleaseGpuFence>;
using GpuBufferPointer = std::unique_ptr<SDL_GPUBuffer, ReleaseGpuBuffer>;
using GpuSamplerPointer = std::unique_ptr<SDL_GPUSampler, ReleaseGpuSampler>;
using GpuShaderPointer = std::unique_ptr<SDL_GPUShader, ReleaseGpuShader>;
using GpuGraphicsPipelinePointer = std::unique_ptr<SDL_GPUGraphicsPipeline, ReleaseGpuGraphicsPipeline>;

} // namespace nexum::render
