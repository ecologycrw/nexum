#pragma once

#include <chrono>
#include <cstdint>
#include <memory>

#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Platform/Window.hpp"
#include "Nexum/Render/DrawList.hpp"
#include "Nexum/Render/FrameStats.hpp"
#include "Nexum/Render/GpuDevice.hpp"
#include "Nexum/Render/GroundStore.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/OverlayList.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/TextureStore.hpp"

namespace nexum::render {

// What happened to a frame sent to the window.
enum class FrameOutcome : std::uint8_t {
    Shown,
    // The window has nothing to show into, as when it is minimized. Nothing was drawn.
    Skipped,
};

// The screen of one window, connected to a GPU device.
// It must be destroyed before its device and before its window.
class WindowTarget {
public:
    [[nodiscard]] static core::Result<WindowTarget> Claim(GpuDevice& device, const platform::Window& window);

    WindowTarget(WindowTarget&& other) noexcept;
    WindowTarget& operator=(WindowTarget&& other) noexcept;
    WindowTarget(const WindowTarget&) = delete;
    WindowTarget& operator=(const WindowTarget&) = delete;
    ~WindowTarget();

    // What the last frame sent to the window asked of the GPU: the counts of its ground, its scene and its
    // overlay, or 0 for a clear, for a frame of copies and for a frame the window skipped (FrameStats). A
    // frame that was refused does not change them. In the player build, they are always 0
    // (kFrameStatsEnabled).
    [[nodiscard]] FrameStats LastFrameStats() const noexcept;

    // How long the last frame sent to the window waited for the screen: until the window had an image to draw
    // into, which is also until the GPU had finished the oldest of the frames on their way. The processor
    // does nothing of the frame in that time. 0 before the first frame, and a frame that was refused before
    // it asked for the image does not change it. In both builds, unlike the counts above.
    [[nodiscard]] std::chrono::nanoseconds LastScreenWait() const noexcept;

    // The size in pixels of the depth of the scenes: that of the image of the window when the last scene was
    // drawn. 0 × 0 before the first scene.
    [[nodiscard]] TextureSize SceneSize() const noexcept;

    // Fills the window with one color and shows it.
    [[nodiscard]] core::Result<FrameOutcome> PresentClear(core::Rgba8 color);

    // Draws a frame and shows it: the clear color of the list, then its copies, in order, at the pixel size
    // the window has now. The handles of the list must come from `store`, a store of the same device: a
    // handle of another store of the same device is not caught, and may name another texture of `store`.
    // Nothing is drawn when the list or the store is refused. A frame never asks for memory (INV-13).
    [[nodiscard]] core::Result<FrameOutcome> Present(const DrawList& list, const TextureStore& store);

    // Draws a frame of 3D and shows it, as OffscreenTarget::DrawScene draws one, at the pixel size the window
    // has now: the depth of the pixels follows the size of the window. The handles of the list must come
    // from `meshes` and `textures`, stores of the same device. Nothing is drawn when the list or a store is
    // refused, when a material has a blending the engine does not know, when a mesh reaches beyond the bones
    // of the list, or when the list has a ground, which needs the store of the forms below. The first scene
    // of a window prepares what the GPU needs to draw scenes into it, the first scene with a way of drawing a
    // mesh makes its pipeline, and the first scene after the window changed its size makes the depth of the
    // new size; these ask for memory. The other scenes never do (INV-13).
    [[nodiscard]] core::Result<FrameOutcome> PresentScene(const SceneList& list, const MeshStore& meshes,
                                                          const TextureStore& textures);

    // Draws a frame of 3D with the overlay over it and shows it, as OffscreenTarget::DrawScene draws one with
    // an overlay, at the pixel size the window has now. Nothing is drawn when the scene is refused or a
    // command draws a texture that is not in `textures`. The first frame with an overlay that has commands
    // makes its pipeline and its buffers of the GPU, and asks for memory; the others do not ask for more
    // (INV-13).
    [[nodiscard]] core::Result<FrameOutcome> PresentScene(const SceneList& list, const MeshStore& meshes,
                                                          const TextureStore& textures,
                                                          const OverlayList& overlay);

    // The two frames above, for a scene that may have a ground, as OffscreenTarget::DrawScene draws one: its
    // handles must come from `grounds`, a store of the same device. The first scene with a ground makes its
    // pipeline and asks for memory; the others do not ask for more (INV-13).
    [[nodiscard]] core::Result<FrameOutcome> PresentScene(const SceneList& list, const MeshStore& meshes,
                                                          const TextureStore& textures,
                                                          const GroundStore& grounds);
    [[nodiscard]] core::Result<FrameOutcome> PresentScene(const SceneList& list, const MeshStore& meshes,
                                                          const TextureStore& textures,
                                                          const GroundStore& grounds,
                                                          const OverlayList& overlay);

private:
    struct State;

    explicit WindowTarget(std::unique_ptr<State> state) noexcept;

    std::unique_ptr<State> m_state;
};

} // namespace nexum::render
