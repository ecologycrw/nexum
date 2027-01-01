#pragma once

// The tools of the map tool (the plan of slice 8, "A ferramenta do mapa"), only in the development build: the
// shell of the authoring tools (Engine/Authoring) in the arrangement of the map tool, with the panels Map,
// Maps, Layers and Around, the Inspector of a cell and of an object, the list of the maps of the cache and
// the map that is open. Since slice 10, also the panel Ground, in front of the panel Map, and the ground of
// the open map in 3D, which is the scene under the tools. MuClient draws what the tools draw in its window
// (App/Private/MapApp.hpp) and gives them its events; the tests run the same tools without a window.

#include <cstdint>
#include <optional>

#include "Mu/Characters/CharactersData.hpp"
#include "Mu/Ground/GroundLoading.hpp"
#include "Mu/MapTool/AroundPanel.hpp"
#include "Mu/MapTool/GroundPanel.hpp"
#include "Mu/MapTool/GroundView.hpp"
#include "Mu/MapTool/HeroOrders.hpp"
#include "Mu/MapTool/LayersPanel.hpp"
#include "Mu/MapTool/MapChoice.hpp"
#include "Mu/MapTool/MapList.hpp"
#include "Mu/MapTool/MapOpening.hpp"
#include "Mu/MapTool/MapPanel.hpp"
#include "Mu/MapTool/MapView.hpp"
#include "Mu/MapTool/MapsPanel.hpp"
#include "Mu/MapTool/ObjectPlaces.hpp"
#include "Mu/MapTool/SessionMap.hpp"
#include "Mu/Online/OnlineClient.hpp"
#include "Mu/Online/ServerAdapter.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/Jobs/JobSystem.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Platform/Window.hpp"
#include "Nexum/Render/GroundStore.hpp"
#include "Nexum/Render/OverlayList.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/TextureStore.hpp"
#include "Nexum/Time/Seconds.hpp"

namespace mu::maptool {

// What the program does after an event of the window that the tools took.
enum class MapToolAnswer : std::uint8_t {
    Continue,
    // End: Esc was pressed, and no panel was using the keyboard.
    Close,
};

// What the tools show of a session.
struct SessionInView {
    // The server, whose state the panel Around shows; null without a session.
    const online::ServerAdapter* server = nullptr;
    // The view of the world that the session fills, or an empty one without a session; never null.
    const world::WorldView* world = nullptr;
    // The client that fills it, whose walks say where each object is now, and that takes the orders of the
    // player from the clicks on the map (HeroOrders.hpp), the only change that the tools make to it; null
    // without a session.
    online::OnlineClient* client = nullptr;
};

// What the tools have on the GPU, and where the ground in 3D starts.
struct ToolsOnGpu {
    // Where the image of the map seen from above and the textures of ImGui go; never null.
    nexum::render::TextureStore* textures = nullptr;
    // Where the ground of the open map goes, with room for ground::kGroundRoom. Without it, null, the tools
    // only have the map seen from above: neither the panel Ground nor the light of its slopes.
    nexum::render::GroundStore* grounds = nullptr;
    // The cell that the camera of the ground looks at when a map opens, until a drag or a session moves it;
    // nothing for the middle of the map.
    std::optional<nexum::gridrpg::GridCell> start = std::nullopt;
};

class MapTools {
public:
    // Makes the shell with its panels and its two kinds of choice, and gives the reading of the list of the
    // maps of `cache` to a worker of `jobs` (MapList). `characters` is the data of the characters and of the
    // monsters, or why there are none. All of them, what `session` and `gpu` point to and `log` must outlive
    // the tools, and the job system must stop before the cache goes.
    //
    // With a ground, the tools open with the panel Ground in front of the panel Map, whatever tab the kept
    // arrangement had there.
    MapTools(nexum::jobs::JobSystem& jobs, const nexum::assets::Vfs* cache, const SessionInView& session,
             const nexum::core::Result<characters::CharactersData>& characters, const ToolsOnGpu& gpu,
             nexum::debug::Logger& log);
    MapTools(const MapTools&) = delete;
    MapTools& operator=(const MapTools&) = delete;
    MapTools(MapTools&&) = delete;
    MapTools& operator=(MapTools&&) = delete;
    // Gives every texture back to the store, and the ground, however far it was sent. A reading that a worker
    // did not end yet has nobody waiting for it, and goes with its job (MapList, MapOpening and
    // ground::GroundLoading).
    ~MapTools();

    // Gives an event of the window to the shell, and says whether it closes the tool: Esc does, unless the
    // shell uses the key, as while the Tools menu is open, which Esc then closes.
    [[nodiscard]] MapToolAnswer OnEvent(const nexum::platform::Event& event) noexcept;

    // A frame of the tools, at the first step of the frame of the program, so after the readings and the
    // ticks of the frame before: opens the first map of the list, when the list is there, nobody asked for a
    // map and there is no session, whose character says which map opens; then the map of the session
    // (SessionMap::FollowWorld) and what is chosen and gone (MapChoice::DropGone); and then the panels draw
    // into the overlay (Overlay), and the camera over the ground goes where the pointer or the character
    // takes it. The ground of a map is asked for in the same frame as the map, also when a panel asks.
    // `target` is the size in pixels of what the frame is drawn into,
    // `sincePrevious` the time since the frame before, and `alpha` how far the drawing is from the last tick
    // to the next one (nexum::time::TickClock::Alpha), for the marks of whoever walks. Returns an error with
    // the reason when the shell cannot fill the overlay (nexum::authoring::ToolShell::EndFrame), which is
    // then empty.
    [[nodiscard]] nexum::core::Result<void> Frame(nexum::platform::PixelSize target,
                                                  nexum::time::Seconds sincePrevious, float alpha);

    // Sends what was read of the ground to the GPU, within the time of a frame (ground::GroundLoading::Step),
    // at the step of the loads, after JobSystem::Poll.
    void SendGround();
    // A tick goes by, for the zoom of the camera.
    void Tick() noexcept { m_groundView.Tick(); }

    // What the last frame of the tools draws, with the textures of the store.
    [[nodiscard]] const nexum::render::OverlayList& Overlay() const noexcept { return m_overlay; }
    // Fills the scene that goes under the overlay: the ground as the camera of the last frame of the tools
    // sees it, with the water of this moment, `sinceStart` after the program started, over the background of
    // the game. Only the background while the panel Ground is not seen, or has no ground. It only reads the
    // tools (INV-04), and asks for no memory (INV-13).
    void FillScene(nexum::render::SceneList& scene, nexum::time::Seconds sinceStart) const;
    // Whether FillScene puts a ground in the scene.
    [[nodiscard]] bool ShowsGround() const noexcept;

    // The map that was asked for last, once the last frame of the tools has it: with its image in the panel
    // Map or, while that panel is closed or behind another tab, with the map open. Null before that, and when
    // another one was asked for since.
    [[nodiscard]] const AskedMap* ShownMap() const noexcept;

    // Chooses a cell of the map that is open for the Inspector, as a click on it does, but without a pointer
    // and also where the mark of an object, which takes the click, is over the cell: the capture of the proof
    // scene (MapCapture.hpp) shows the one of the character. Without a map that is open, or for a cell that
    // it does not have, what was chosen stays.
    void ChooseCell(nexum::gridrpg::GridCell cell) noexcept;

    // The cells of the map of the character of the session, for the program to give them to the client, whose
    // walks need them; null while another map is open (SessionMap::GridOfHero).
    [[nodiscard]] const nexum::gridrpg::AttributeGrid* GridOfHero() const noexcept {
        return m_session.GridOfHero();
    }

    // The shell, for the window that shows the tools: its arrangement and its fields of text.
    [[nodiscard]] nexum::authoring::ToolShell& Shell() noexcept { return m_shell; }
    // The list of the maps and the map asked for: the capture of the proof scene waits for both.
    [[nodiscard]] const MapList& List() const noexcept { return m_list; }
    [[nodiscard]] const MapOpening& Opening() const noexcept { return m_opening; }
    // The ground of the map asked for; null in tools without one.
    [[nodiscard]] const ground::AskedGround* Ground() const noexcept;
    // What the camera sees of it in the last frame of the tools (GroundView::Sight).
    [[nodiscard]] const std::optional<GroundSight>& Sight() const noexcept { return m_groundView.Sight(); }
    // The panel of the list, the one of the layers, the one of the objects of the session and the one of the
    // ground, which is null in tools without one, for the tests.
    [[nodiscard]] const MapsPanel& Maps() const noexcept { return *m_maps; }
    [[nodiscard]] const LayersPanel& Layers() const noexcept { return *m_layers; }
    [[nodiscard]] const AroundPanel& Around() const noexcept { return *m_around; }
    [[nodiscard]] const GroundPanel* GroundIn3D() const noexcept { return m_groundPanel; }

private:
    void OpenFirstMap();
    // Asks for the ground of the map that was asked for since the last call.
    void OpenGround();
    // The ground of the map asked for, once the whole of it is on the GPU; null before that, and without one.
    [[nodiscard]] const ground::LoadedGround* ReadyGround() const noexcept;

    nexum::render::TextureStore* m_textures;
    bool m_hasSession;
    // The panels point to these, so they go after the shell.
    MapList m_list;
    MapOpening m_opening;
    MapView m_view;
    // Nothing in tools without a ground.
    std::optional<ground::GroundLoading> m_ground;
    // How many maps had been asked for when the ground was asked for last (MapOpening::Requests).
    std::uint64_t m_groundRequest = 0;
    GroundView m_groundView;
    ObjectPlaces m_places;
    SessionMap m_session;
    // The panels Map and Ground share them.
    HeroOrders m_orders;
    nexum::authoring::ToolShell m_shell;
    // The choice of the shell, with its two kinds.
    MapChoice m_choice;
    // The shell owns the panels.
    const GroundPanel* m_groundPanel = nullptr;
    const MapPanel* m_map = nullptr;
    const MapsPanel* m_maps = nullptr;
    const LayersPanel* m_layers = nullptr;
    const AroundPanel* m_around = nullptr;
    nexum::render::OverlayList m_overlay;
    // Whether the last frame filled the overlay.
    bool m_framed = false;
    // The opening of the map that was open in the last frame (AskedMap::opening); 0 without one.
    std::uint64_t m_framedOpening = 0;
};

} // namespace mu::maptool
