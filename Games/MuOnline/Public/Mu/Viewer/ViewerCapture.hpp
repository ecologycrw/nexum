#pragma once

// The capture of the model viewer, only in the development build (the plan of slice 4, "O visualizador", and
// its spec, "Prova visual"): MuClient --capture FILE --authoring draws, without a window, a model as the
// viewer shows it, with the camera it starts with, at tick 10 with α 0.5, in 640 × 480 pixels. Without
// --model, the model is the proof scene of the viewer, a puppet of its own made in the code, without anything
// of the game (CA-18); with --model, a model of the converted cache, whose capture stays outside the
// repository (INV-17).
//
// The puppet: a body and an arm in boxes, with 3 bones (the body, the arm and the hand) and one clip of 4
// keys that raises the arm to the side, and one mesh in each state of the meshes: the body opaque, with a
// checkerboard and the letter "F", which shows an image mirrored or upside down; the arm cut and blended,
// with holes, through which its back face shows, in a color of its own, and a border half transparent; and a
// glow at the hand, added to what is behind it. The viewer starts the clip at 0.25 key per tick, so at tick
// 10 with α 0.5 the frame is 2.625, and the pose blends key 1 and key 2, the keys in the middle of the clip.
//
// Since slice 5, MuClient --capture FILE --authoring --tools draws the proof scene with the tools of the
// viewer over it (Mu/Viewer/ViewerTools.hpp), as the window shows them, in 1024 × 768 pixels (CA-15 of slice
// 5).

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "Mu/Viewer/ModelViewer.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Render/GpuDevice.hpp"
#include "Nexum/Render/OffscreenTarget.hpp"
#include "Nexum/Time/Seconds.hpp"

namespace mu::viewer {

// The size of a capture of the viewer without its tools.
inline constexpr nexum::render::TargetSize kCaptureSize{.width = 640, .height = 480};
// The size of the capture of the proof scene with the tools, where every control of the panel Controls fits
// under the scene in the default arrangement.
inline constexpr nexum::render::TargetSize kToolsCaptureSize{.width = 1024, .height = 768};

// The tick a capture draws, and how far it is from it to the next one.
inline constexpr std::uint64_t kCaptureTick = 10;
inline constexpr float kCaptureAlpha = 0.5F;

// The longest a capture waits for its model to load: far longer than any model of the cache takes.
inline constexpr nexum::time::Seconds kCaptureLoadingPatience{60.0};

// The name of the puppet of the proof scene, as the log and the title give it.
inline constexpr std::string_view kProofPuppetName = "proof/puppet";

// A model to capture: the VFS that has it, its name, which gives its path in the VFS as --model does
// (mu::assets::ModelPathOf), and the folders of textures where the textures of its materials are looked for,
// in their order, as ModelViewer::Start takes them: empty, the folder of the model.
struct CaptureSource {
    std::unique_ptr<nexum::assets::Vfs> vfs;
    std::string name;
    std::vector<std::string> textureFolders;
};

// The proof scene of the viewer: a VFS that holds, in memory, the puppet and its three textures, as the
// importer would write them to the cache. Refuses only when a file of the puppet cannot be written or
// mounted, which would be an error of the code.
[[nodiscard]] nexum::core::Result<CaptureSource> ProofSceneSource();

// Brings a viewer whose model is already shown, and that has run no tick, to what a capture draws: 2 frames
// of 200 ms run 5 ticks each, and 20 ms more is half a tick. Refuses what Frame refuses.
[[nodiscard]] nexum::core::Result<void> RunToTheCapture(ModelViewer& viewer);

// Loads the model of the source on the workers, as the viewer does, brings it to what a capture draws, draws
// it on the GPU without a window and reads the image back. Writes to the log what the viewer writes, and then
// the meshes and the triangles drawn. Refuses, with the reason: a model that does not load, or not within
// kCaptureLoadingPatience, a model that the viewer cannot draw, and a failure of the GPU.
[[nodiscard]] nexum::core::Result<nexum::core::Image>
CaptureModel(nexum::render::GpuDevice& device, const CaptureSource& source, nexum::debug::Logger& log);

// Draws the proof scene of the viewer (ProofSceneSource) as CaptureModel does, in kToolsCaptureSize, with the
// tools of the viewer over the scene, as the window shows them in the default arrangement (CA-15 of slice 5):
// the tools have no cache, so the panel Models says that none is open, and the puppet is chosen for the
// Inspector, though it is in no list (ViewerTools::ChooseModelOfViewer). Each frame runs the tools and then
// the viewer, as the window does; before the frames of RunToTheCapture, the tools draw a few frames without
// ticks, which lay their panels out. The frames of the tools have no wall time either, and no pointer, so the
// image is always the same. Writes to the log what CaptureModel writes, with the draws of the tools. Refuses
// what CaptureModel refuses, and a frame of the tools that cannot fill its overlay.
[[nodiscard]] nexum::core::Result<nexum::core::Image>
CaptureProofSceneWithTools(nexum::render::GpuDevice& device, nexum::debug::Logger& log);

} // namespace mu::viewer
