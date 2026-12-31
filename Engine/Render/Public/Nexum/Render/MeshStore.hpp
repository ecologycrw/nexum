#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>

#include "Nexum/Core/Handle.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Render/GpuDevice.hpp"

namespace nexum::render {

// A vertex of a mesh, as the vertex stage of the models reads it (Private/Shaders/Model.vert.hlsl): 36 bytes,
// with no gap. The position is in the space of its bone, and the normal in the space of its own bone, which
// may be another one.
struct MeshVertex {
    core::Vec3 position;
    core::Vec3 normal;
    core::Vec2 uv;
    std::uint16_t positionBone = 0;
    std::uint16_t normalBone = 0;

    friend bool operator==(const MeshVertex&, const MeshVertex&) = default;
};

static_assert(sizeof(MeshVertex) == 36);

// A mesh of the GPU. Only this module sees what is inside; the rest of the engine holds a MeshHandle.
struct Mesh;

// A reference to a mesh of a MeshStore (III.6 of the reference spec): once the mesh is released, the handle
// is refused, even when its place holds another mesh.
using MeshHandle = core::Handle<Mesh>;

// The meshes of one GPU device, each in a buffer of vertices and a buffer of indices, three indices for each
// triangle. The store holds a fixed number of them and never grows. It must be destroyed before its device.
class MeshStore {
public:
    [[nodiscard]] static core::Result<MeshStore> Create(GpuDevice& device, std::uint32_t capacity);

    MeshStore(MeshStore&& other) noexcept;
    MeshStore& operator=(MeshStore&& other) noexcept;
    MeshStore(const MeshStore&) = delete;
    MeshStore& operator=(const MeshStore&) = delete;
    ~MeshStore();

    // Sends a mesh to the GPU. The GPU has it before it runs any later frame. A mesh without vertices or
    // without triangles, an index count that is not a multiple of 3, an index beyond the vertices, more than
    // 4 GiB of vertices and indices together, and a full store are refused.
    [[nodiscard]] core::Result<MeshHandle> Upload(std::span<const MeshVertex> vertices,
                                                  std::span<const std::uint32_t> indices);

    // Releases the mesh. Returns false, and changes nothing, when the handle is refused. A frame already sent
    // to the GPU still draws the mesh: the GPU frees it afterwards.
    bool Release(MeshHandle mesh) noexcept;

    // How many bones of the palette the mesh reaches: one more than the highest bone of a position or a
    // normal. Nothing when the handle is refused.
    [[nodiscard]] std::optional<std::uint32_t> BoneCountOf(MeshHandle mesh) const noexcept;

    [[nodiscard]] std::uint32_t Count() const noexcept;
    [[nodiscard]] std::uint32_t Capacity() const noexcept;

private:
    struct State;
    friend struct MeshStoreAccess;
    template <typename Store>
    friend struct StoreDevice;

    explicit MeshStore(std::unique_ptr<State> state) noexcept;

    std::unique_ptr<State> m_state;
};

} // namespace nexum::render
