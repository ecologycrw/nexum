#pragma once

// The capture of the map tool, only in the development build (CA-17 of slice 8, CA-18 of slice 9, CA-23 of
// slice 10 and their specs, "Prova visual"): MuClient --capture FILE --authoring --map draws, without a
// window, a cache or a server, the tools of the map tool as its window shows them (MapTools.hpp), in the
// default arrangement, over a proof scene of the Nexum's own, made in the code, without anything of the game.
//
// The scene is a small map with a region of each attribute, a few cells with two of them, and the letter "F",
// which shows a map that is mirrored or upside down; and a session on it: the character in the middle, whose
// cell is chosen for the Inspector, another player, a monster that stands and one that walks. The character
// walks too, to where the player sends it, with the way that it still has and the cross on that cell; both of
// them are in the middle of a step, between two cells. The map reaches the tools as a map of a cache does,
// from files in memory, read by the workers; the session is the online client of the program, with a server
// of the scene that says what the scene has it say. The names of the monsters are of the scene too, and not
// of the data file of the characters, so the image depends on nothing outside the program.
//
// Since slice 10, the map also has its ground in 3D, with the water lower than the field and a hill, and the
// scene comes in two: with the ground in front, as the window opens, and with only the map seen from above,
// as before that slice. The camera over the ground sees fewer cells than the map seen from above shows, so
// each of the two has places of its own for who is in it, and only the one with the ground has a pointer, on
// the bank of the water, for the mark of the cell under it. MuClient captures the one with the ground; the
// other one is for the tests of the map seen from above.

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/Characters/CharactersData.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/Render/GpuDevice.hpp"
#include "Nexum/Render/OffscreenTarget.hpp"
#include "Nexum/Time/Seconds.hpp"

namespace mu::maptool {

// The size of the capture, the one of the window of the map tool.
inline constexpr nexum::render::TargetSize kMapCaptureSize{.width = 1280, .height = 768};

// The longest the capture waits for the workers to read the scene: far longer than they take.
inline constexpr nexum::time::Seconds kMapCapturePatience{60.0};

// What the tools of the scene have in the center: the ground in 3D in front of the map seen from above, or
// only the map, as in tools without a ground.
enum class MapProofCenter : std::uint8_t { GroundAndMap, OnlyMap };

// The proof scene of the map tool.
struct MapProofScene {
    // The cache, in memory: the index, which lists a few maps, and the files of the map of the scene. The
    // others are only lines of the list, and have no file.
    std::unique_ptr<nexum::assets::Vfs> cache;
    // The map of the scene, which the tool opens by itself, because it is the one of the character.
    assets::AttributeGridNumbers map;
    // Only the numbers and the names of the two monsters are filled.
    characters::CharactersData characters;
    // What the server of the scene says first, in order: the character on its map, and then the objects, all
    // of them standing.
    std::vector<world::WorldEvent> entry;
    // What it says in the first tick with the map open, the one in which the character begins to walk to
    // `target`, the cell where the player sends it.
    std::vector<world::WorldEvent> walks;
    nexum::gridrpg::GridCell target;
    // How many ticks they walk, that one included, until the moment of the capture.
    int walkTicks = 0;
    // The cell of the character at that moment, where its step ends. In the scene with only the map, it is
    // the one in the middle of the map.
    nexum::gridrpg::GridCell heroCell;
    // The cell of the ground that the pointer is over; nothing without a pointer.
    std::optional<nexum::gridrpg::GridCell> pointedCell;
};

// Refuses only when a file of the scene cannot be written or mounted, which would be an error of the code.
[[nodiscard]] nexum::core::Result<MapProofScene> MakeMapProofScene(MapProofCenter center);

// Opens the scene in the map tool, draws it on the GPU without a window and reads the image back. The session
// has a fixed number of ticks, the tools draw a fixed number of frames, all of the same time, whatever the
// time that the workers take, and the water is the one of kGroundCaptureMoment (GroundCapture.hpp), so the
// image is always the same. Nothing is read from the user folder or written to it. Writes to the log what the
// tools write, and then what was drawn. Refuses, with the reason: a map or a ground that does not open, or
// not within kMapCapturePatience, a character that does not take the order to walk, a cell under the pointer
// that the camera does not see, a frame of the tools without the map or that cannot fill its overlay, and a
// failure of the GPU.
[[nodiscard]] nexum::core::Result<nexum::core::Image>
CaptureMapProofScene(nexum::render::GpuDevice& device, MapProofCenter center, nexum::debug::Logger& log);

} // namespace mu::maptool
