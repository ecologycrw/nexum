#pragma once

// The capture of the ground of a map of the cache, only in the development build (CA-20 of slice 10; the
// plan, "A ferramenta do mapa"): MuClient --capture FILE --authoring --map --ground --cache FOLDER [--at X,Y]
// draws, without a window and without the tools, what the panel Ground of the map tool shows of a map when it
// opens, in the whole image. The image of a map of the game never goes to the repository (INV-17).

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

} // namespace mu::maptool
