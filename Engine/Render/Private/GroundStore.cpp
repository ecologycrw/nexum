#include "Nexum/Render/GroundStore.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include <SDL3/SDL.h>

#include "Nexum/Core/Assert.hpp"

#include "BufferUpload.hpp"
#include "GpuColor.hpp"
#include "GpuDeviceAccess.hpp"
#include "GroundStoreAccess.hpp"
#include "TextureUpload.hpp"

namespace nexum::render {

namespace {

constexpr std::size_t kCornersPerCell = 4;

// The two triangles of a cell, by its corners: they share the side from the first corner to the third.
constexpr std::array<std::uint32_t, 6> kCellTriangles{0, 1, 2, 0, 2, 3};

[[nodiscard]] core::Result<void> CheckCells(std::span<const GroundVertex> vertices) {
    if (vertices.empty()) {
        return core::MakeError("a part of a ground needs at least one cell");
    }
    if (vertices.size() % kCornersPerCell != 0) {
        return core::MakeError("a part of a ground needs four vertices for each cell, not " +
                               std::to_string(vertices.size()) + " vertices");
    }
    const std::uint64_t cells = vertices.size() / kCornersPerCell;
    const std::uint64_t bytes = std::uint64_t{vertices.size_bytes()} + (cells * sizeof(kCellTriangles));
    if (bytes > std::numeric_limits<std::uint32_t>::max()) {
        return core::MakeError("a part of a ground may have at most 4294967295 bytes, not " +
                               std::to_string(bytes));
    }
    for (std::size_t place = 0; place < vertices.size(); ++place) {
        const MovingTextures moving = vertices[place].moving;
        if (moving > MovingTextures::Both) {
            return core::MakeError("vertex " + std::to_string(place) +
                                   " of the ground says in an unknown way which textures move (" +
                                   std::to_string(static_cast<unsigned>(moving)) + ")");
        }
    }
    return {};
}

[[nodiscard]] std::vector<std::uint32_t> TrianglesOf(std::size_t vertexCount) {
    std::vector<std::uint32_t> indices;
    indices.reserve(vertexCount / kCornersPerCell * kCellTriangles.size());
    // CheckCells keeps the number of vertices within 32 bits.
    for (std::uint32_t first = 0; first < vertexCount; first += kCornersPerCell) {
        for (const std::uint32_t corner : kCellTriangles) {
            indices.push_back(first + corner);
        }
    }
    return indices;
}

// How far the vertices reach in the textures and in the light grid.
void MeasureReach(GroundMesh& mesh, std::span<const GroundVertex> vertices) noexcept {
    for (const GroundVertex& vertex : vertices) {
        mesh.textureCount = std::max(
            {mesh.textureCount, std::uint32_t{vertex.baseTexture} + 1, std::uint32_t{vertex.topTexture} + 1});
        mesh.light.columns = std::max(mesh.light.columns, std::uint32_t{vertex.lightColumn} + 1);
        mesh.light.rows = std::max(mesh.light.rows, std::uint32_t{vertex.lightRow} + 1);
    }
}

[[nodiscard]] core::Result<void> CheckColors(LightGridSize size, std::span<const core::Rgba8> colors) {
    const std::uint64_t corners = std::uint64_t{size.columns} * size.rows;
    if (colors.size() != corners) {
        return core::MakeError("a light of " + std::to_string(size.columns) + "x" +
                               std::to_string(size.rows) + " corners needs " + std::to_string(corners) +
                               " colors, not " + std::to_string(colors.size()));
    }
    return {};
}

[[nodiscard]] core::Result<void> CheckLight(LightGridSize size, std::span<const core::Rgba8> colors) {
    constexpr std::uint32_t kMostCorners = GroundStore::kMaxLightSide;
    if (size.columns == 0 || size.rows == 0 || size.columns > kMostCorners || size.rows > kMostCorners) {
        return core::MakeError("the light of a ground must have between 1 and " +
                               std::to_string(kMostCorners) + " corners on each side, not " +
                               std::to_string(size.columns) + "x" + std::to_string(size.rows));
    }
    return CheckColors(size, colors);
}

// Sends the colors to the buffer of the light, before any frame submitted later. The buffers cycle
// (RecordBufferUpload), so nothing here waits for the GPU.
[[nodiscard]] core::Result<void> SendLight(SDL_GPUDevice* device, const GroundLight& light,
                                           std::span<const core::Rgba8> colors) {
    SDL_GPUCommandBuffer* const commands = SDL_AcquireGPUCommandBuffer(device);
    if (commands == nullptr) {
        return tl::unexpected(SdlFailure("could not start the GPU commands"));
    }
    const BufferContent content{.buffer = light.colors.get(), .bytes = std::as_bytes(colors)};
    if (auto recorded =
            RecordBufferUpload(device, commands, light.upload.get(), content, "the light of the ground");
        !recorded) {
        SDL_CancelGPUCommandBuffer(commands);
        return recorded;
    }
    if (!SDL_SubmitGPUCommandBuffer(commands)) {
        return tl::unexpected(SdlFailure("could not submit the light of the ground"));
    }
    return {};
}

// The buffers of a part on the GPU, still without what goes in them.
[[nodiscard]] core::Result<GroundMesh> MakeMesh(SDL_GPUDevice* device, std::span<const GroundVertex> vertices,
                                                std::span<const std::uint32_t> indices) {
    // CheckCells keeps both sizes within 32 bits.
    auto vertexBuffer = CreateGpuBuffer(device, SDL_GPU_BUFFERUSAGE_VERTEX,
                                        static_cast<std::uint32_t>(vertices.size_bytes()), "vertex buffer");
    if (!vertexBuffer) {
        return tl::unexpected(vertexBuffer.error());
    }
    auto indexBuffer = CreateGpuBuffer(device, SDL_GPU_BUFFERUSAGE_INDEX,
                                       static_cast<std::uint32_t>(indices.size_bytes()), "index buffer");
    if (!indexBuffer) {
        return tl::unexpected(indexBuffer.error());
    }
    GroundMesh mesh{.vertices = std::move(*vertexBuffer),
                    .indices = std::move(*indexBuffer),
                    .indexCount = static_cast<std::uint32_t>(indices.size()),
                    .textureCount = 0,
                    .light = {}};
    MeasureReach(mesh, vertices);
    return mesh;
}

// Whether there is room for this many more.
template <typename T>
[[nodiscard]] core::Result<void> CheckRoom(const core::HandlePool<T>& pool, const char* what,
                                           std::size_t more = 1) {
    if (more > pool.Capacity() - pool.Size()) {
        return core::MakeError("the ground store is full (" + std::to_string(pool.Capacity()) + " " + what +
                               ")");
    }
    return {};
}

} // namespace

core::Result<GroundStore> GroundStore::Create(GpuDevice& device, GroundCounts capacity) {
    if (capacity.meshes == 0 || capacity.textures == 0 || capacity.lights == 0) {
        return core::MakeError("a ground store needs room for at least one mesh, one stack and one light");
    }
    return GroundStore(std::make_unique<State>(GpuDeviceAccess::Native(device), capacity));
}

GroundStore::GroundStore(std::unique_ptr<State> state) noexcept : m_state(std::move(state)) {}

GroundStore::GroundStore(GroundStore&& other) noexcept = default;

GroundStore& GroundStore::operator=(GroundStore&& other) noexcept = default;

GroundStore::~GroundStore() = default;

core::Result<GroundMeshHandle> GroundStore::UploadMesh(std::span<const GroundVertex> vertices) {
    const std::array parts{vertices};
    auto sent = UploadMeshes(parts);
    if (!sent) {
        return tl::unexpected(sent.error());
    }
    return sent->front();
}

core::Result<std::vector<GroundMeshHandle>>
GroundStore::UploadMeshes(std::span<const std::span<const GroundVertex>> parts) {
    for (const std::span<const GroundVertex> vertices : parts) {
        if (auto valid = CheckCells(vertices); !valid) {
            return tl::unexpected(valid.error());
        }
    }
    if (auto room = CheckRoom(m_state->meshes, "meshes", parts.size()); !room) {
        return tl::unexpected(room.error());
    }
    if (parts.empty()) {
        return std::vector<GroundMeshHandle>{};
    }
    // The triangles stay here until the GPU has a copy of them.
    std::vector<std::vector<std::uint32_t>> indices;
    std::vector<GroundMesh> meshes;
    std::vector<BufferContent> contents;
    indices.reserve(parts.size());
    meshes.reserve(parts.size());
    contents.reserve(parts.size() * 2);
    for (const std::span<const GroundVertex> vertices : parts) {
        indices.push_back(TrianglesOf(vertices.size()));
        auto mesh = MakeMesh(m_state->device, vertices, indices.back());
        if (!mesh) {
            return tl::unexpected(mesh.error());
        }
        contents.push_back({.buffer = mesh->vertices.get(), .bytes = std::as_bytes(vertices)});
        contents.push_back(
            {.buffer = mesh->indices.get(), .bytes = std::as_bytes(std::span(indices.back()))});
        meshes.push_back(*std::move(mesh));
    }
    if (auto sent = SubmitBufferUpload(m_state->device, contents); !sent) {
        return tl::unexpected(sent.error());
    }
    std::vector<GroundMeshHandle> handles;
    handles.reserve(meshes.size());
    for (GroundMesh& mesh : meshes) {
        const auto added = m_state->meshes.Add(std::move(mesh));
        // CheckRoom counted the places.
        NEXUM_ASSERT(added.has_value());
        handles.push_back(*added);
    }
    return handles;
}

core::Result<GroundTexturesHandle> GroundStore::UploadTextures(const TextureStack& stack) {
    if (auto room = CheckRoom(m_state->textures, "stacks"); !room) {
        return tl::unexpected(room.error());
    }
    auto texture = UploadTexture(m_state->device, TextureContent{.type = SDL_GPU_TEXTURETYPE_2D_ARRAY,
                                                                 .size = stack.Size(),
                                                                 .layers = stack.LayerCount(),
                                                                 .pixels = stack.Pixels()});
    if (!texture) {
        return tl::unexpected(texture.error());
    }
    return m_state->textures.Add(GroundTextures{.gpu = std::move(*texture), .layers = stack.LayerCount()});
}

core::Result<GroundLightHandle> GroundStore::UploadLight(LightGridSize size,
                                                         std::span<const core::Rgba8> colors) {
    if (auto valid = CheckLight(size, colors); !valid) {
        return tl::unexpected(valid.error());
    }
    if (auto room = CheckRoom(m_state->lights, "lights"); !room) {
        return tl::unexpected(room.error());
    }
    SDL_GPUDevice* const device = m_state->device;
    // At most 4096 x 4096 corners of 4 bytes: 64 MiB.
    const auto bytes = static_cast<std::uint32_t>(colors.size_bytes());
    auto buffer = CreateGpuBuffer(device, SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ, bytes,
                                  "buffer of the light of the ground");
    if (!buffer) {
        return tl::unexpected(buffer.error());
    }
    auto upload = CreateUploadBuffer(device, bytes, "upload buffer of the light of the ground");
    if (!upload) {
        return tl::unexpected(upload.error());
    }
    GroundLight light{.colors = std::move(*buffer), .upload = std::move(*upload), .size = size};
    if (auto sent = SendLight(device, light, colors); !sent) {
        return tl::unexpected(sent.error());
    }
    return m_state->lights.Add(std::move(light));
}

core::Result<void> GroundStore::ChangeLight(GroundLightHandle light, std::span<const core::Rgba8> colors) {
    const GroundLight* const found = m_state->lights.Find(light);
    if (found == nullptr) {
        return core::MakeError("the light to change is not in the ground store");
    }
    if (auto valid = CheckColors(found->size, colors); !valid) {
        return valid;
    }
    return SendLight(m_state->device, *found, colors);
}

bool GroundStore::Release(GroundMeshHandle mesh) noexcept {
    return m_state->meshes.Remove(mesh);
}

bool GroundStore::Release(GroundTexturesHandle textures) noexcept {
    return m_state->textures.Remove(textures);
}

bool GroundStore::Release(GroundLightHandle light) noexcept {
    return m_state->lights.Remove(light);
}

GroundCounts GroundStore::Count() const noexcept {
    return {.meshes = m_state->meshes.Size(),
            .textures = m_state->textures.Size(),
            .lights = m_state->lights.Size()};
}

GroundCounts GroundStore::Capacity() const noexcept {
    return {.meshes = m_state->meshes.Capacity(),
            .textures = m_state->textures.Capacity(),
            .lights = m_state->lights.Capacity()};
}

} // namespace nexum::render
