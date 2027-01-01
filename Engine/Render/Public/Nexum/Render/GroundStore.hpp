#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "Nexum/Core/Handle.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Render/GpuDevice.hpp"
#include "Nexum/Render/TextureStack.hpp"

namespace nexum::render {

// Which of the two textures of a cell move. The ground of the scene says how far they are at each frame
// (GroundMovement).
enum class MovingTextures : std::uint8_t { None = 0, Base = 1, Top = 2, Both = 3 };

// A corner of a cell of a ground, as the vertex stage reads it (Private/Shaders/Ground.vert.hlsl): 36 bytes,
// with no gap. Each cell has its own four corners, because its textures are of the whole cell.
struct GroundVertex {
    // In the world.
    core::Vec3 position;
    // The place of the corner in the texture at the base and in the one on top. Both repeat beyond 0 and 1,
    // and V = 0 is the top row of the image.
    core::Vec2 baseUv;
    core::Vec2 topUv;
    // The corner of the light grid whose color this one takes.
    std::uint16_t lightColumn = 0;
    std::uint16_t lightRow = 0;
    // The numbers of the two textures in the stack. The GPU reads those of the first corner of the cell, for
    // the whole cell. Both must be in the stack: a cell with no texture on top repeats that of the base, with
    // a topAlpha of 0.
    std::uint8_t baseTexture = 0;
    std::uint8_t topTexture = 0;
    // How much of the texture on top is seen at this corner: 0 is only the base, and 255 only the top.
    std::uint8_t topAlpha = 0;
    MovingTextures moving = MovingTextures::None;

    friend bool operator==(const GroundVertex&, const GroundVertex&) = default;
};

static_assert(sizeof(GroundVertex) == 36);

// How many corners a light grid has in each direction.
struct LightGridSize {
    std::uint32_t columns = 0;
    std::uint32_t rows = 0;

    friend bool operator==(const LightGridSize&, const LightGridSize&) = default;
};

// What a ground has on the GPU. Only this module sees what is inside; the rest of the engine holds handles.
struct GroundMesh;
struct GroundTextures;
struct GroundLight;

// References to what a GroundStore holds (III.6 of the reference spec): once it is released, the handle is
// refused, even when its place holds another one.
using GroundMeshHandle = core::Handle<GroundMesh>;
using GroundTexturesHandle = core::Handle<GroundTextures>;
using GroundLightHandle = core::Handle<GroundLight>;

// How many of each thing a GroundStore holds, or has room for.
struct GroundCounts {
    std::uint32_t meshes = 0;
    std::uint32_t textures = 0;
    std::uint32_t lights = 0;

    friend bool operator==(const GroundCounts&, const GroundCounts&) = default;
};

// The grounds of one GPU device, each in three pieces: the meshes of its parts, the stack of its textures and
// the light of its corners. The light is apart, so another light changes only it. The store holds a fixed
// number of each and never grows. It must be destroyed before its device.
class GroundStore {
public:
    // The most corners of a light grid on each side. Every GPU lets a shader read that many.
    static constexpr std::uint32_t kMaxLightSide = 4096;

    // A store with room for `capacity`, at least one of each.
    [[nodiscard]] static core::Result<GroundStore> Create(GpuDevice& device, GroundCounts capacity);

    GroundStore(GroundStore&& other) noexcept;
    GroundStore& operator=(GroundStore&& other) noexcept;
    GroundStore(const GroundStore&) = delete;
    GroundStore& operator=(const GroundStore&) = delete;
    ~GroundStore();

    // Sends a part of a ground: four vertices for each cell, going around it. The cell is drawn as two
    // triangles, the corners 0, 1 and 2 and the corners 0, 2 and 3, so its diagonal goes from the first
    // corner to the third. Only their front is drawn, the side from which the corners turn counterclockwise.
    // The GPU has the part before it runs any later frame. A part without cells, a number of vertices that is
    // not a multiple of 4, an unknown `moving`, more than 4 GiB and a full store are refused.
    [[nodiscard]] core::Result<GroundMeshHandle> UploadMesh(std::span<const GroundVertex> vertices);

    // Sends several parts of a ground in one trip to the GPU, and gives their handles in the same order. The
    // trip is what takes time, much more than the vertices, so a ground of many parts goes several at a time.
    // The parts are the ones of UploadMesh, with the same refusals; with more than 4 GiB in all of them, or
    // more parts than the store has room for, they are refused too. When one of them is refused, none is
    // sent.
    [[nodiscard]] core::Result<std::vector<GroundMeshHandle>>
    UploadMeshes(std::span<const std::span<const GroundVertex>> parts);

    // Sends the textures of a ground. The GPU has them before it runs any later frame. A full store is
    // refused.
    [[nodiscard]] core::Result<GroundTexturesHandle> UploadTextures(const TextureStack& stack);

    // Sends the light of a ground: the color of each corner of its grid, row by row. The colors are already
    // what a screen shows, and what spreads over the triangles is them; their alpha is not read. The GPU has
    // the light before it runs any later frame. A side outside 1 to kMaxLightSide, another number of colors
    // and a full store are refused.
    [[nodiscard]] core::Result<GroundLightHandle> UploadLight(LightGridSize size,
                                                              std::span<const core::Rgba8> colors);

    // Another light in the place of this one, of the same size. It does not wait for the GPU: a frame already
    // sent keeps the light it had, and the next ones have the new one. It goes to the GPU apart from the
    // frames, and SDL may ask for memory for it: it is for a light that changes now and then (TD-0088). A
    // light that is not in the store and another number of colors are refused, and the light stays as it was.
    [[nodiscard]] core::Result<void> ChangeLight(GroundLightHandle light,
                                                 std::span<const core::Rgba8> colors);

    // Releases one of the pieces. Returns false, and changes nothing, when the handle is refused. A frame
    // already sent to the GPU still draws it: the GPU frees it afterwards.
    bool Release(GroundMeshHandle mesh) noexcept;
    bool Release(GroundTexturesHandle textures) noexcept;
    bool Release(GroundLightHandle light) noexcept;

    [[nodiscard]] GroundCounts Count() const noexcept;
    [[nodiscard]] GroundCounts Capacity() const noexcept;

private:
    struct State;
    friend struct GroundStoreAccess;
    template <typename Store>
    friend struct StoreDevice;

    explicit GroundStore(std::unique_ptr<State> state) noexcept;

    std::unique_ptr<State> m_state;
};

} // namespace nexum::render
