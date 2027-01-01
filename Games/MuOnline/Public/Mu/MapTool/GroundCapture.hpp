#pragma once

// The capture of the ground of a map, only in the development build (CA-20 and CA-23 of slice 10; the plan,
// "A ferramenta do mapa"): MuClient --capture FILE --authoring --map --ground [--cache FOLDER [--at X,Y]]
// draws, without a window and without the tools, what the panel Ground of the map tool shows of a map when it
// opens, in the whole image. The image of a map of the game never goes to the repository (INV-17).
//
// Without --cache, it is the proof scene of the ground (specs/0010-chao-em-3d/spec.md, "Prova visual"): a
// small map of the Nexum's own, made in the code, without anything of the game. It has grass, and a path that
// goes into it softly; a river lower than the field, with its banks, whose water the wave bends; a hill; the
// letter "F" on the ground, upright for the camera, which shows a world that is mirrored or upside down; a
// shade that only the light of the map gives; and the background in a hole and past the edges of the map.

#include <memory>
#include <optional>

#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/Render/GpuDevice.hpp"
#include "Nexum/Render/OffscreenTarget.hpp"
#include "Nexum/Time/Seconds.hpp"

namespace mu::maptool {

// The size of the capture, the one of the examples of the camera in the knowledge center.
inline constexpr nexum::render::TargetSize kGroundCaptureSize{.width = 1280, .height = 768};

// The moment of the water, since the program started, whatever the time that the loading takes.
inline constexpr nexum::time::Seconds kGroundCaptureMoment{5.0};

// The longest the capture waits for the workers to read the cache: far longer than they take.
inline constexpr nexum::time::Seconds kGroundCapturePatience{60.0};

// Draws the ground of the first map of the list of the cache (MapList), and reads the image back. The camera
// is the one of the game at its first distance, over the middle of the cell `at`, or of the map without one,
// and the slopes have the default light (ground::kDefaultSlopeLight). Writes to the log which ground it is
// and how much of it was drawn. Refuses, with the reason: a cache whose maps cannot be listed, a ground that
// cannot be drawn, or that is not whole on the GPU within kGroundCapturePatience, and a failure of the GPU.
[[nodiscard]] nexum::core::Result<nexum::core::Image>
CaptureGround(nexum::render::GpuDevice& device, const nexum::assets::Vfs& cache,
              std::optional<nexum::gridrpg::GridCell> at, nexum::debug::Logger& log);

// The cache of the proof scene, in memory: the index with its only map, and the files of that map. Refuses
// only when one of them cannot be written or mounted, which would be an error of the code.
[[nodiscard]] nexum::core::Result<std::unique_ptr<nexum::assets::Vfs>> MakeGroundProofScene();

// CaptureGround with the proof scene, over the middle of its map. The image is always the same.
[[nodiscard]] nexum::core::Result<nexum::core::Image>
CaptureGroundProofScene(nexum::render::GpuDevice& device, nexum::debug::Logger& log);

} // namespace mu::maptool
