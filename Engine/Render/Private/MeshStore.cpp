#include "Nexum/Render/MeshStore.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <limits>
#include <string>
#include <utility>

#include <SDL3/SDL.h>

#include "BufferUpload.hpp"
#include "GpuDeviceAccess.hpp"
#include "MeshStoreAccess.hpp"

namespace nexum::render {

namespace {

constexpr std::size_t kIndicesPerTriangle = 3;

[[nodiscard]] core::Result<void> CheckShape(std::span<const MeshVertex> vertices,
                                            std::span<const std::uint32_t> indices) {
    if (vertices.empty()) {
        return core::MakeError("a mesh needs at least one vertex");
    }
    if (indices.empty()) {
        return core::MakeError("a mesh needs at least one triangle");
    }
    if (indices.size() % kIndicesPerTriangle != 0) {
        return core::MakeError("a mesh needs three indices for each triangle, not " +
                               std::to_string(indices.size()) + " indices");
    }
    const std::uint64_t bytes = std::uint64_t{vertices.size_bytes()} + std::uint64_t{indices.size_bytes()};
    if (bytes > std::numeric_limits<std::uint32_t>::max()) {
        return core::MakeError("a mesh may have at most 4294967295 bytes of vertices and indices, not " +
                               std::to_string(bytes));
    }
    for (std::size_t position = 0; position < indices.size(); ++position) {
        if (indices[position] >= vertices.size()) {
            return core::MakeError("index " + std::to_string(position) + " of the mesh is " +
                                   std::to_string(indices[position]) + ", beyond its " +
                                   std::to_string(vertices.size()) + " vertices");
        }
    }
    return {};
}

[[nodiscard]] std::uint32_t BoneCount(std::span<const MeshVertex> vertices) noexcept {
    std::uint32_t highest = 0;
    for (const MeshVertex& vertex : vertices) {
        highest = std::max({highest, std::uint32_t{vertex.positionBone}, std::uint32_t{vertex.normalBone}});
    }
    return highest + 1;
}

} // namespace

core::Result<MeshStore> MeshStore::Create(GpuDevice& device, std::uint32_t capacity) {
    if (capacity == 0) {
        return core::MakeError("a mesh store needs room for at least one mesh");
    }
    return MeshStore(std::make_unique<State>(GpuDeviceAccess::Native(device), capacity));
}

MeshStore::MeshStore(std::unique_ptr<State> state) noexcept : m_state(std::move(state)) {}

MeshStore::MeshStore(MeshStore&& other) noexcept = default;

MeshStore& MeshStore::operator=(MeshStore&& other) noexcept = default;

MeshStore::~MeshStore() = default;

core::Result<MeshHandle> MeshStore::Upload(std::span<const MeshVertex> vertices,
                                           std::span<const std::uint32_t> indices) {
    if (auto valid = CheckShape(vertices, indices); !valid) {
        return tl::unexpected(valid.error());
    }
    if (Count() == Capacity()) {
        return core::MakeError("the mesh store is full (" + std::to_string(Capacity()) + " meshes)");
    }
    SDL_GPUDevice* const device = m_state->device;
    // CheckShape keeps both sizes within 32 bits.
    const auto vertexBytes = static_cast<std::uint32_t>(vertices.size_bytes());
    const auto indexBytes = static_cast<std::uint32_t>(indices.size_bytes());
    auto vertexBuffer = CreateGpuBuffer(device, SDL_GPU_BUFFERUSAGE_VERTEX, vertexBytes, "vertex buffer");
    if (!vertexBuffer) {
        return tl::unexpected(vertexBuffer.error());
    }
    auto indexBuffer = CreateGpuBuffer(device, SDL_GPU_BUFFERUSAGE_INDEX, indexBytes, "index buffer");
    if (!indexBuffer) {
        return tl::unexpected(indexBuffer.error());
    }
    const std::array contents{BufferContent{.buffer = vertexBuffer->get(), .bytes = std::as_bytes(vertices)},
                              BufferContent{.buffer = indexBuffer->get(), .bytes = std::as_bytes(indices)}};
    if (auto sent = SubmitBufferUpload(device, contents); !sent) {
        return tl::unexpected(sent.error());
    }
    return m_state->meshes.Add(Mesh{.vertices = std::move(*vertexBuffer),
                                    .indices = std::move(*indexBuffer),
                                    .indexCount = static_cast<std::uint32_t>(indices.size()),
                                    .boneCount = BoneCount(vertices)});
}

bool MeshStore::Release(MeshHandle mesh) noexcept {
    return m_state->meshes.Remove(mesh);
}

std::optional<std::uint32_t> MeshStore::BoneCountOf(MeshHandle mesh) const noexcept {
    const Mesh* const found = m_state->meshes.Find(mesh);
    if (found == nullptr) {
        return std::nullopt;
    }
    return found->boneCount;
}

std::uint32_t MeshStore::Count() const noexcept {
    return m_state->meshes.Size();
}

std::uint32_t MeshStore::Capacity() const noexcept {
    return m_state->meshes.Capacity();
}

} // namespace nexum::render
