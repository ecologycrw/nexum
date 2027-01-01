#pragma once

// The loading of the ground of a map, from the cache to the GPU, in two phases (the plan of slice 10, "O chão
// no módulo MU"), in both builds. A worker reads the grids, the light and the textures of the map through the
// VFS, checks them (INV-12) and makes everything that the GPU takes; then the main thread sends it, piece by
// piece, until the budget of time of the frame is spent, and leaves the rest for the next frame. So no
// frame waits for the disk, nor for the making (INV-06).
//
// One map is there at a time, and it is one thing only: asking for another one lets go at once of its parts,
// its textures and its light. Until the new one is whole on the GPU, there is no ground to draw. The map that
// was asked for last is the only one that counts, whatever the order in which the workers end.

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/Ground/GroundLight.hpp"
#include "Mu/Ground/GroundNumbers.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/GridRpg/Grid/HeightGrid.hpp"
#include "Nexum/GridRpg/Light/LightGrid.hpp"
#include "Nexum/GridRpg/Terrain/GroundParts.hpp"
#include "Nexum/GridRpg/Terrain/ViewVolume.hpp"
#include "Nexum/Jobs/JobSystem.hpp"
#include "Nexum/Render/GroundStore.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Time/Seconds.hpp"

namespace mu::ground {

// The time of a frame for sending what was read to the GPU (docs/ARCHITECTURE.md, "O quadro", step 4).
inline constexpr nexum::time::Seconds kGroundSendingBudget{0.002};

// The largest side of a texture of the ground, in pixels, and of the image of the light. The largest one of
// the game has 512. It is a choice of Nexum, so a broken cache does not take the memory of the computer.
inline constexpr std::uint32_t kLargestGroundTextureSide = 1024;

// The room that a GroundStore needs for the ground of any map.
inline constexpr nexum::render::GroundCounts kGroundRoom{
    .meshes = (kLargestMapSide / nexum::gridrpg::kGroundPartSide) *
              (kLargestMapSide / nexum::gridrpg::kGroundPartSide),
    .textures = 1,
    .lights = 1};
static_assert(kLargestMapSide % nexum::gridrpg::kGroundPartSide == 0);
static_assert(kGroundRoom.meshes <= nexum::render::SceneList::kMaxGroundParts);

// A part of the ground on the GPU, and the box around it, which says whether a camera sees it (ViewVolume).
struct GroundPartOnGpu {
    nexum::gridrpg::WorldBox box;
    nexum::render::GroundMeshHandle mesh;
};

// The ground of a map, whole on the GPU, and what the frames need of it on the computer.
struct LoadedGround {
    // For the camera, the mouse and the marks.
    nexum::gridrpg::HeightGrid heights;
    // The light of the corners with the choice for the slopes that the loading has (GroundLoading::Slopes),
    // which is the one on the GPU.
    nexum::gridrpg::LightGrid light;
    std::vector<GroundPartOnGpu> parts;
    nexum::render::GroundTexturesHandle textures;
    nexum::render::GroundLightHandle lightOnGpu;
};

enum class AskedGroundState : std::uint8_t {
    // No map was asked for yet.
    None,
    // A worker reads the map, or the job system did not complete its job yet (JobSystem::Poll).
    Reading,
    // The main thread sends it to the GPU, a little in each frame.
    Sending,
    // It is whole on the GPU.
    Ready,
    // It cannot be drawn: a file is missing or not valid, the map has a special ground, or the GPU refused a
    // piece of it. Nothing of it is on the GPU.
    Refused,
};

// The map that was asked for last, and what came of it.
struct AskedGround {
    AskedGroundState state = AskedGroundState::None;
    // Which map it is; it says nothing while no map was asked for.
    assets::AttributeGridNumbers map;
    // The ground; nothing unless Ready.
    std::optional<LoadedGround> ground;
    // Why there is none, ready to be shown; empty unless Refused.
    std::string refusal;
};

class GroundLoading {
public:
    // A clock that only goes forward, from any start. The tests give one of their own.
    using Clock = std::function<nexum::time::Seconds()>;

    // `cache` may be null, when no cache is open: every map is then refused. `store` needs room for
    // kGroundRoom. The job system must stop before the VFS of the cache is destroyed, because a worker may
    // still be reading it. The loading may go before a reading ends: what the worker read then goes with the
    // job, without a word in the log. The four must outlive the loading. Without a clock, it uses the
    // monotonic one.
    GroundLoading(nexum::jobs::JobSystem& jobs, const nexum::assets::Vfs* cache,
                  nexum::render::GroundStore& store, nexum::debug::Logger& log, Clock clock = {});
    GroundLoading(const GroundLoading&) = delete;
    GroundLoading& operator=(const GroundLoading&) = delete;
    GroundLoading(GroundLoading&&) = delete;
    GroundLoading& operator=(GroundLoading&&) = delete;
    // Releases what is on the GPU, also of a map that was being sent.
    ~GroundLoading();

    // Asks for the ground of a map, in place of the one before, which goes from the GPU at once. The number
    // of the folder says the ground, the heights, the light and the textures; the one of the grid, which
    // attributes of the cells count, as in the map seen from above. A map that is there, or on its way, is
    // not read again; one that was refused is. A map with a special ground (SpecialGroundOf) is refused at
    // once, without reading anything.
    void Open(assets::AttributeGridNumbers map);

    // Moves the loading on, on the main thread, once per frame, after JobSystem::Poll. Once the worker has
    // read the map, sends it to the GPU: the textures, the light and then the parts, a few of them together.
    // Each of these is one trip to the GPU. One goes at least, and then more while the time of the call stays
    // below `budget`, so the last one may take longer than what was left; the textures do by themselves.
    // Never waits for the worker nor for the GPU. Writes to the log when the ground is whole, or why it is
    // refused.
    void Step(nexum::time::Seconds budget = kGroundSendingBudget);

    // Chooses the light of the slopes, for the ground that is there, or on its way, and for the next ones. No
    // map is loaded again: on the GPU, only the light of the ground changes, before this returns (TD-0088).
    // It asks for memory, so it is for a choice of the person, and not for every frame. A choice that the
    // GPU refuses leaves the map refused, with the reason, so the light that is seen is always the one of
    // Slopes.
    void UseSlopes(SlopeLight choice);
    // The one that was chosen last: kDefaultSlopeLight until then.
    [[nodiscard]] SlopeLight Slopes() const noexcept { return m_slopes; }

    // The map that was asked for last. The reference is good until the next Open.
    [[nodiscard]] const AskedGround& Asked() const noexcept;

private:
    struct Loading;

    nexum::jobs::JobSystem* m_jobs;
    const nexum::assets::Vfs* m_cache;
    nexum::render::GroundStore* m_store;
    nexum::debug::Logger* m_log;
    Clock m_clock;
    SlopeLight m_slopes = kDefaultSlopeLight;
    // Never null, and a new one for each map asked for: what is on the GPU goes with it. Only the loading
    // keeps it. The job looks at it without keeping it (CacheReading), so a map that is no longer wanted has
    // nowhere to arrive.
    std::shared_ptr<Loading> m_loading;
};

} // namespace mu::ground
