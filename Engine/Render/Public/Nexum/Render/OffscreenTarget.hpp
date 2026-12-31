#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>

#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Render/DrawList.hpp"
#include "Nexum/Render/FrameStats.hpp"
#include "Nexum/Render/GpuDevice.hpp"
#include "Nexum/Render/GroundStore.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/OverlayList.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/TextureStore.hpp"

namespace nexum::render {

struct TargetSize {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
};

// An image the GPU draws into without any window, and whose pixels can be read back.
// It is how the visual proof and the parity scenes capture a frame (docs/VISUAL.md).
// The target must be destroyed before its device.
class OffscreenTarget {
public:
    static constexpr std::uint32_t kMaxSide = kMaxTextureSide;

    // How many frames may wait for the GPU at once. Drawing or clearing first waits for the GPU to finish the
    // oldest of them. Without the limit, a loop that draws faster than the GPU piles up frames, and SDL asks
    // for memory for each frame beyond the ones it keeps ready (INV-13). One frame, and not the two of a
    // window, because SDL takes a finished command buffer back only when the next one is submitted: with two
    // frames it sometimes needs a third buffer, depending on the speed of the GPU, and on Metal the first use
    // of a buffer asks for memory, even long after the warm-up. With one frame, SDL uses the same two buffers
    // in turn.
    static constexpr std::size_t kFramesInFlight = 1;

    [[nodiscard]] static core::Result<OffscreenTarget> Create(GpuDevice& device, TargetSize size);

    OffscreenTarget(OffscreenTarget&& other) noexcept;
    OffscreenTarget& operator=(OffscreenTarget&& other) noexcept;
    OffscreenTarget(const OffscreenTarget&) = delete;
    OffscreenTarget& operator=(const OffscreenTarget&) = delete;
    ~OffscreenTarget();

    [[nodiscard]] TargetSize Size() const noexcept;

    // What the last frame sent to the GPU asked of it: the counts of its ground, its scene and its overlay,
    // or 0 for a clear and for a frame of copies (FrameStats). A frame that was refused does not change them.
    // In the player build, they are always 0 (kFrameStatsEnabled).
    [[nodiscard]] FrameStats LastFrameStats() const noexcept;

    // Fills the whole image with one color. It counts as a frame for kFramesInFlight.
    [[nodiscard]] core::Result<void> Clear(core::Rgba8 color);

    // Draws a frame: the clear color of the list, then its copies, in order. The handles of the list must
    // come from `store`, a store of the same device: a handle of another store of the same device is not
    // caught, and may name another texture of `store`. Nothing is drawn when the list or the store is
    // refused. A frame never asks for memory (INV-13), and it may wait for the GPU (kFramesInFlight).
    [[nodiscard]] core::Result<void> Draw(const DrawList& list, const TextureStore& store);

    // Draws a frame of 3D: the clear color of the list, then its meshes in the order of
    // SceneList::DrawingOrder, placed by the bones of the list, lit by its light, seen by its camera and
    // drawn as their materials say. The handles of the list must come from `meshes` and `textures`, stores of
    // the same device. Nothing is drawn when the list or a store is refused, when a material has a blending
    // the engine does not know, when a mesh reaches beyond the bones of the list, or when the list has a
    // ground, which needs the store of the forms below. The first scene of a
    // target prepares what the GPU needs to draw scenes, and the first scene with a way of drawing a mesh
    // (the blending, the sides and the depth of its material) makes its pipeline; both ask for memory. The
    // other scenes never do (INV-13), and they may wait for the GPU (kFramesInFlight).
    [[nodiscard]] core::Result<void> DrawScene(const SceneList& list, const MeshStore& meshes,
                                               const TextureStore& textures);

    // Draws a frame of 3D as above, and then, in the same frame, the overlay over it, with no depth: the
    // commands in their order, each with its texture (by its TextureSampling, clamped to the edges) times the
    // color of each vertex, mixed by their alpha with what the target has, only inside its clip rectangle cut
    // to the target, and without changing the alpha of the target. The textures of the overlay come from
    // `textures`, as those of the scene. Nothing is drawn when the scene is refused or a command draws a
    // texture that is not in `textures`. An empty overlay draws only the scene. The first frame with an
    // overlay that has commands makes its pipeline and its buffers of the GPU, with room for a full list, and
    // asks for memory; the others do not ask for more (INV-13), and they may wait for the GPU
    // (kFramesInFlight).
    [[nodiscard]] core::Result<void> DrawScene(const SceneList& list, const MeshStore& meshes,
                                               const TextureStore& textures, const OverlayList& overlay);

    // The two frames above, for a scene that may have a ground: its handles must come from `grounds`, a store
    // of the same device. The ground is drawn before the meshes, with the same depth (GroundDraw). Nothing is
    // drawn when the ground is refused: a part, the textures or the light that are not in the store, a part
    // with a texture beyond the stack, or one that reaches beyond the corners of the light. The first scene
    // with a ground makes its pipeline and asks for memory; the others do not ask for more (INV-13).
    [[nodiscard]] core::Result<void> DrawScene(const SceneList& list, const MeshStore& meshes,
                                               const TextureStore& textures, const GroundStore& grounds);
    [[nodiscard]] core::Result<void> DrawScene(const SceneList& list, const MeshStore& meshes,
                                               const TextureStore& textures, const GroundStore& grounds,
                                               const OverlayList& overlay);

    // Waits for the GPU and copies the image back, with the pixels of everything drawn before.
    [[nodiscard]] core::Result<core::Image> ReadImage();

private:
    struct State;

    explicit OffscreenTarget(std::unique_ptr<State> state) noexcept;

    std::unique_ptr<State> m_state;
};

} // namespace nexum::render
