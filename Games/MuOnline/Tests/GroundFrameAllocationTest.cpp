// CA-22 of slice 10 (INV-13): the frames of MuClient with the map tool, whole, ask for no memory with the
// ground in 3D in front, while the camera, the water and the marks move: in a live session, where the camera
// goes with the character and a person uses the mouse over the ground, and without a session, where only the
// person moves it. The program is the one of MapAppFrameAllocationTest.cpp (MapAppFrames.hpp), and the
// session, the one of WalkingSession.hpp. The same session with the map seen from above is in
// MapWalkFrameAllocationTest.cpp, and the drawing of the ground alone, in
// Engine/Render/Tests/GroundAllocationTest.cpp.
//
// What is not a common frame happens before the count, and may ask for memory: the loading of the map and of
// its ground, and the first time of each thing that the person does, of the longest way and of the most parts
// of the ground in one frame, for which the lists of ImGui and of SDL grow. The tests check that the measured
// frames had no longer way and no more parts. The other light of the slopes is not in the frames either: it
// changes only when a person chooses it, and it asks for memory (TD-0088).
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "AllocationCounter.hpp"
#include "Mu/App/ClientOptions.hpp"
#include "Mu/Ground/GroundNumbers.hpp"
#include "Mu/MapTool/GroundPanel.hpp"
#include "Mu/MapTool/MapChoice.hpp"
#include "Mu/MapTool/MapLayers.hpp"
#include "Mu/MapTool/MapTools.hpp"
#include "Mu/Online/LiveServer.hpp"
#include "Mu/Online/OnlineClient.hpp"
#include "Mu/Rules/HeroWalk.hpp"
#include "Mu/World/Directions.hpp"
#include "Mu/World/MapAttributes.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Platform/Input.hpp"
#include "Nexum/Render/GroundStore.hpp"
#include "Nexum/Render/OverlayList.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Time/Seconds.hpp"

#include "ClientSession.hpp"
#include "GroundTestCache.hpp"
#include "MapAppFrames.hpp"
#include "MapTestCache.hpp"
#include "MapWithWalks.hpp"
#include "MeasuredFrames.hpp"
#include "ViewerShell.hpp"
#include "WalkingSession.hpp"
#include "WalkingWorld.hpp"

namespace {

using frame_allocations::AllocationCounter;
using frame_allocations::AllocationTally;
using map_app_frames::ProgramInMemory;
using measured_frames::kMeasuredFrames;
using nexum::core::DVec3;
using nexum::core::Rgba8;
using nexum::core::Vec2;
using nexum::gridrpg::GridCell;
using nexum::platform::EventKind;
using nexum::platform::MouseButton;
using nexum::render::GroundMeshHandle;
using nexum::time::Seconds;
using walking_session::kAnswers;

// --- The map ---------------------------------------------------------------------------------------------

// How many the crowd has: what a frame asks for does not go by how many equal marks it has, and with the 200
// of the other tests, the frames take more than twice as long here.
constexpr std::size_t kCrowd = 40;

// One of the crowd walks only on these cells, of the special height, where nobody has a mark over the ground.
constexpr std::int32_t kSpecialRow = 137;
constexpr std::int32_t kFirstSpecialColumn = 103;
constexpr std::int32_t kLastSpecialColumn = 107;

// The map of the session, with hills and with water in patches all over it, so every view of it has water.
[[nodiscard]] std::vector<map_test_cache::CacheFile> FilesOfTheMap() {
    const nexum::gridrpg::AttributeGrid cells = walking_session::Map();
    ground_test_cache::MapOfCache map =
        ground_test_cache::HillyMap(map_with_walks::kLorencia.folder, cells.Size());
    for (std::int32_t y = 0; y < map.size.rows; ++y) {
        for (std::int32_t x = 0; x < map.size.columns; ++x) {
            map.attributes[map.size.PlaceOf({.x = x, .y = y})] = cells.At({.x = x, .y = y}).value();
        }
    }
    for (std::int32_t x = kFirstSpecialColumn; x <= kLastSpecialColumn; ++x) {
        map.attributes[map.size.PlaceOf({.x = x, .y = kSpecialRow})] = mu::world::kSpecialHeight;
    }
    // The last of the textures is the water, in stripes, which are seen to move.
    constexpr std::uint32_t kSide = 64;
    nexum::core::Image stripes(kSide, kSide, Rgba8{.r = 40, .g = 90, .b = 200, .a = 255});
    for (std::uint32_t y = 0; y < kSide; ++y) {
        for (std::uint32_t x = kSide / 2; x < kSide; ++x) {
            stripes.At(x, y) = Rgba8{.r = 230, .g = 240, .b = 250, .a = 255};
        }
    }
    const std::uint8_t last = map.textures.back().number;
    map.textures.back() = {.number = mu::ground::kWaterTexture,
                           .image = std::move(stripes),
                           .original = {.width = kSide, .height = kSide}};
    std::ranges::replace(map.lower, last, mu::ground::kWaterTexture);

    std::vector<map_test_cache::CacheFile> files = ground_test_cache::FilesOf(map);
    files.push_back(map_test_cache::IndexFile(
        {{nexum::assets::CacheResultKind::CellField, map_test_cache::PathOf(map_with_walks::kLorencia)}}));
    return files;
}

// --- The person ------------------------------------------------------------------------------------------

// Where an event of the person happens.
enum class Place : std::uint8_t {
    // Over the ground: near its left and its right sides, and in its middle, where the character is while the
    // camera follows it, and whoever was chosen by its line.
    LeftOfTheGround,
    RightOfTheGround,
    MiddleOfTheGround,
    // The button over the ground that has the camera follow the character again.
    FollowButton,
    // The line of the other player who stands, in the panel Around.
    LineOfStander,
};

// An event of the person, in a frame of its own, because ImGui takes each one at the start of its next frame:
// from this many frames after the request with this place in the cycle of the answers of the server. Without
// a session, there is only one place.
struct Act {
    std::size_t request = 0;
    int frame = 0;
    EventKind kind = EventKind::PointerMoved;
    Place place = Place::MiddleOfTheGround;
    MouseButton button = MouseButton::Left;
    float wheel = 0.0F;
};

// The acts of a person, one after the other, a few frames from each one to the next.
class Acts {
public:
    // The next ones start this many frames after this request.
    void From(std::size_t request, int frame) {
        m_request = request;
        m_frame = frame;
    }

    void Click(Place place, MouseButton button = MouseButton::Left) {
        Add(EventKind::PointerMoved, place);
        Add(EventKind::MouseButtonPressed, place, button);
        Add(EventKind::MouseButtonReleased, place, button);
    }

    void Drag(Place from, Place to) {
        Add(EventKind::PointerMoved, from);
        Add(EventKind::MouseButtonPressed, from);
        Add(EventKind::PointerMoved, Place::MiddleOfTheGround);
        Add(EventKind::PointerMoved, to);
        Add(EventKind::MouseButtonReleased, to);
    }

    // Turns the wheel, and stays there until the camera gets to where it goes.
    void TurnWheel(float steps) {
        constexpr int kFramesOfTheZoom = 20;
        Add(EventKind::PointerMoved, Place::LeftOfTheGround);
        m_acts.push_back({.request = m_request,
                          .frame = m_frame,
                          .kind = EventKind::WheelTurned,
                          .place = Place::LeftOfTheGround,
                          .wheel = steps});
        m_frame += kFramesOfTheZoom;
    }

    // The frame after the last one.
    [[nodiscard]] int End() const noexcept { return m_frame; }
    [[nodiscard]] std::vector<Act> Take() noexcept { return std::move(m_acts); }

private:
    void Add(EventKind kind, Place place, MouseButton button = MouseButton::Left) {
        constexpr int kFramesOfAnAct = 3;
        m_acts.push_back(
            {.request = m_request, .frame = m_frame, .kind = kind, .place = place, .button = button});
        m_frame += kFramesOfAnAct;
    }

    std::vector<Act> m_acts;
    std::size_t m_request = 0;
    int m_frame = 0;
};

// The nearest of the eight distances of the camera, the farthest, and back to the one where it starts.
void AddZoom(Acts& acts) {
    acts.TurnWheel(3.0F);
    acts.TurnWheel(-7.0F);
    acts.TurnWheel(4.0F);
}

// --- What the frames showed ------------------------------------------------------------------------------

// The parts of the ground in one frame, with more room than the frames of these tests need.
class PartsOfFrame {
public:
    void Take(std::span<const GroundMeshHandle> parts) noexcept {
        m_count = std::min(parts.size(), m_parts.size());
        std::ranges::copy(parts.first(m_count), m_parts.begin());
    }

    [[nodiscard]] std::size_t Count() const noexcept { return m_count; }

    // Whether this frame has a part that the other one does not.
    [[nodiscard]] bool HasMoreThan(const PartsOfFrame& other) const noexcept {
        return std::ranges::any_of(
            All(), [&other](GroundMeshHandle part) { return std::ranges::count(other.All(), part) == 0; });
    }

private:
    [[nodiscard]] std::span<const GroundMeshHandle> All() const noexcept {
        return std::span(m_parts).first(m_count);
    }

    std::array<GroundMeshHandle, 64> m_parts{};
    std::size_t m_count = 0;
};

// What the frames showed, in plain numbers, so that counting asks for no memory. Each one is how many frames
// had it.
struct SeenOnTheGround {
    // The GPU drew every part of the ground that the scene had.
    int withGround = 0;
    // A part came into view, and one left it.
    int partCame = 0;
    int partWent = 0;
    // The most parts of one frame, and the most that two frames in a row both had: SDL takes turns with two
    // command buffers (OffscreenTarget::kFramesInFlight), and each one keeps a list of what it drew.
    std::size_t mostParts = 0;
    std::size_t mostPartsTwice = 0;
    // The water was farther than in the frame before.
    int waterMoved = 0;
    // The camera went with the character on its walk, was taken over the map by the drag, and went nearer or
    // farther by the wheel, with nobody moving what it looks at.
    int followedTheWalk = 0;
    int dragged = 0;
    int zoomed = 0;
    // Over the ground: the cell under the pointer; whoever has a mark, by the color of the others; and the
    // way of the character, by the corners of its color, which are more than the ones of its mark and of the
    // cross of its order together.
    int withPointedCell = 0;
    int withMarks = 0;
    int withWay = 0;
    // The character had a way to go, by its walk.
    int hadWay = 0;
    // The Inspector had a cell, and somebody.
    int withChosenCell = 0;
    int withChosenObject = 0;
    // The character had the order of a click on the ground, and on the mark of the one who stands.
    int orderedToACell = 0;
    int orderedToAMark = 0;
    // The rounds of the person that ended.
    int rounds = 0;
};

// The corners that ImGui gives the cross: two for each end of its two lines, as for each point of the way.
constexpr std::size_t kCornersOfTheCross = 8;

// The corners of these colors in the window of the panel, in the last frame.
struct CornersOnTheGround {
    std::size_t pointedCell = 0;
    std::size_t hero = 0;
    std::size_t others = 0;
};

[[nodiscard]] CornersOnTheGround CountTheCorners() {
    const auto colorOf = [](Rgba8 color) { return IM_COL32(color.r, color.g, color.b, color.a); };
    const ImU32 pointed = colorOf(mu::maptool::kPointedCellColor);
    const ImU32 hero = colorOf(mu::maptool::kHeroMarkColor);
    const ImU32 others = colorOf(mu::maptool::kNpcOrMonsterMarkColor);
    CornersOnTheGround corners;
    if (const ImDrawData* const drawData = ImGui::GetDrawData(); drawData != nullptr) {
        for (const ImDrawList* const list : drawData->CmdLists) {
            if (list->_OwnerName == nullptr || !std::string_view(list->_OwnerName).ends_with("###Ground")) {
                continue;
            }
            for (const ImDrawVert& corner : list->VtxBuffer) {
                corners.pointedCell += corner.col == pointed ? 1U : 0U;
                corners.hero += corner.col == hero ? 1U : 0U;
                corners.others += corner.col == others ? 1U : 0U;
            }
        }
    }
    return corners;
}

// --- The program with the person -------------------------------------------------------------------------

// MuClient with the map tool on the ground, the session of `parts` and the person. `requests` counts the
// requests to walk of the session so far, and is asked once for each frame; without a session, it counts the
// rounds of the person.
class GroundInUse {
public:
    GroundInUse(std::string_view name, mu::app::OnlineParts parts, std::vector<Act> acts,
                std::size_t requestsInARound, std::function<std::uint64_t()> requests,
                nexum::debug::Logger& log)
        : m_client(parts.client.get()), m_program(name, OptionsFor(m_client), FilesOfTheMap(),
                                                  std::move(parts), log, map_app_frames::Tab::Ground),
          m_acts(std::move(acts)), m_requestsInARound(requestsInARound),
          m_countRequests(std::move(requests)) {}

    [[nodiscard]] ProgramInMemory& Program() noexcept { return m_program; }
    [[nodiscard]] const walking_session::WalksSeen& Walks() const noexcept { return m_walks; }
    [[nodiscard]] const SeenOnTheGround& Seen() const noexcept { return m_seen; }

    // What the warm-up had the most of: the longest way, and the parts that both command buffers of the
    // measured frames drew.
    struct Largest {
        std::size_t way = 0;
        std::size_t parts = 0;
    };

    // Opens the map, and runs two rounds, with the GPU without work between them, as in the other tests of
    // the tools (MapAppFrameAllocationTest.cpp): from then on, the command buffers are the ones of the
    // measured frames (GpuDevice::WaitForIdle). Then it starts to count again.
    [[nodiscard]] Largest WarmUp() {
        m_program.OpenTheMap();
        RunUntil(1);
        REQUIRE(m_program.WaitForIdle());
        m_seen.mostPartsTwice = 0;
        m_parts = {};
        RunUntil(2);
        const Largest largest{.way = m_walks.longestWay, .parts = m_seen.mostPartsTwice};
        m_walks = {};
        m_seen = {};
        m_program.ForgetCounts();
        return largest;
    }

    // Runs `count` whole frames, with the acts of the person, and returns how many failed.
    [[nodiscard]] int Run(int count) {
        int failed = 0;
        for (int frame = 0; frame < count; ++frame) {
            const bool acted = ActWhenDue();
            // The tools draw the character where the ticks of the frame before left it.
            const std::optional<Vec2> hero = PlaceOfHero();
            m_seen.hadWay += HasWay() ? 1 : 0;
            const bool framed = m_program.Frame();
            failed += acted && framed ? 0 : 1;
            if (m_client != nullptr) {
                m_walks.Look(*m_client, kCrowd);
            }
            LookAtTheScene();
            LookAtTheCamera(hero);
            LookAtTheTool();
        }
        return failed;
    }

private:
    // With a session, the character goes around the points of --walk.
    [[nodiscard]] static mu::app::ClientOptions OptionsFor(const mu::online::OnlineClient* client) {
        mu::app::ClientOptions options;
        if (client != nullptr) {
            options.walkPoints = {walking_session::kRound.begin(), walking_session::kRound.end()};
        }
        return options;
    }

    // Frames until this many rounds ended: one of the session takes about 800.
    void RunUntil(int rounds) {
        constexpr int kMostFrames = 2500;
        int frames = 0;
        while (m_seen.rounds < rounds) {
            REQUIRE(frames < kMostFrames);
            REQUIRE(Run(1) == 0);
            ++frames;
        }
    }

    // Gives the window the event of the person for this frame, if there is one, and says whether its place
    // was on the screen and the program goes on.
    [[nodiscard]] bool ActWhenDue() {
        const std::uint64_t requests = m_countRequests();
        m_framesSince = requests == m_requests ? m_framesSince + 1 : 0;
        m_requests = requests;
        const Act& act = m_acts[m_nextAct];
        if (requests == 0 || (requests - 1) % m_requestsInARound != act.request ||
            m_framesSince < act.frame) {
            return true;
        }
        const std::optional<Vec2> place = At(act.place);
        if (!place) {
            return false;
        }
        m_isPressed = act.kind == EventKind::MouseButtonPressed ||
                      (m_isPressed && act.kind != EventKind::MouseButtonReleased);
        m_nextAct = (m_nextAct + 1) % m_acts.size();
        m_seen.rounds += m_nextAct == 0 ? 1 : 0;
        return m_program.Give(act.kind, *place, act.button, act.wheel);
    }

    [[nodiscard]] std::optional<Vec2> At(Place place) const {
        const mu::maptool::GroundPanel& panel = *m_program.Tools().GroundIn3D();
        const nexum::render::ClipRect area = panel.SceneArea();
        const auto inside = [&area](float across) {
            return Vec2{static_cast<float>(area.x) + (static_cast<float>(area.width) * across),
                        static_cast<float>(area.y) + (static_cast<float>(area.height) * 0.5F)};
        };
        switch (place) {
        case Place::LeftOfTheGround:
            return inside(0.15F);
        case Place::RightOfTheGround:
            return inside(0.85F);
        case Place::MiddleOfTheGround:
            return inside(0.5F);
        case Place::FollowButton:
            return panel.FollowButtonMiddle();
        case Place::LineOfStander:
            return m_program.Tools().Around().LineMiddle(walking_session::kStander);
        }
        return std::nullopt;
    }

    // Where the character is, in cells, by the walk of the client, and not by the tools.
    [[nodiscard]] std::optional<Vec2> PlaceOfHero() const {
        const auto* const walk = m_client != nullptr ? m_client->WalkOf(walking_session::kHero) : nullptr;
        if (walk == nullptr) {
            return std::nullopt;
        }
        const Vec2 from = walking_world::MiddleOf(walk->PositionBefore());
        return from + ((walking_world::MiddleOf(walk->Position()) - from) * m_program.Alpha());
    }

    // Whether the character has a way to go, which the tools draw.
    [[nodiscard]] bool HasWay() const {
        const mu::rules::HeroWalk* const walk = m_client != nullptr ? m_client->WalkOfHero() : nullptr;
        return walk != nullptr && (walk->Walk().IsWalking() || !walk->CellsToAsk().empty());
    }

    void LookAtTheScene() {
        const nexum::render::SceneList& scene = *m_program.Scene();
        PartsOfFrame parts;
        parts.Take(scene.GroundParts());
        const nexum::render::PassStats drawn = m_program.Target().LastFrameStats().ground;
        m_seen.withGround += drawn.draws > 0 && drawn.draws == parts.Count() && drawn.triangles > 0 ? 1 : 0;
        m_seen.partCame += parts.HasMoreThan(m_parts) ? 1 : 0;
        m_seen.partWent += m_parts.HasMoreThan(parts) ? 1 : 0;
        m_seen.mostParts = std::max(m_seen.mostParts, parts.Count());
        m_seen.mostPartsTwice = std::max(m_seen.mostPartsTwice, std::min(parts.Count(), m_parts.Count()));
        m_parts = parts;
        m_seen.waterMoved += scene.Ground().movement != m_water ? 1 : 0;
        m_water = scene.Ground().movement;
    }

    // The eye is as far along +X as along -Y from what it looks at (the plan of slice 10, "Comportamento: a
    // câmera"): its x + y is the one of that place at every distance, and its x - y grows with the distance.
    void LookAtTheCamera(const std::optional<Vec2>& hero) {
        constexpr double kCellSide = mu::ground::kHeightRules.cellSide;
        // A hundredth of a cell.
        constexpr double kStill = 1.0;
        const DVec3 eye = m_program.Tools().Sight()->camera.Eye();
        const double place = eye.x + eye.y;
        const bool isOverHero = hero && std::abs(place - ((double{hero->x} + hero->y) * kCellSide)) < kStill;
        // While the camera goes with the character, without what the walk changes.
        const double away = eye.x - eye.y - (isOverHero ? (double{hero->x} - hero->y) * kCellSide : 0.0);
        const bool looksElsewhere = std::abs(place - m_place) > kStill;
        const bool isOverHeroStill = isOverHero && m_wasOverHero;
        m_seen.followedTheWalk += looksElsewhere && isOverHeroStill ? 1 : 0;
        m_seen.dragged += looksElsewhere && !isOverHero && m_isPressed ? 1 : 0;
        const bool looksAtTheSame = isOverHeroStill || (!looksElsewhere && !isOverHero && !m_wasOverHero);
        m_seen.zoomed += looksAtTheSame && std::abs(away - m_away) > kStill ? 1 : 0;
        m_place = place;
        m_away = away;
        m_wasOverHero = isOverHero;
    }

    void LookAtTheTool() {
        const CornersOnTheGround corners = CountTheCorners();
        m_seen.withPointedCell += corners.pointedCell > 0 ? 1 : 0;
        m_seen.withMarks += corners.others > 0 ? 1 : 0;
        // Only its mark, before the first way.
        m_cornersOfTheMark =
            m_cornersOfTheMark == 0 ? corners.hero : std::min(m_cornersOfTheMark, corners.hero);
        m_seen.withWay +=
            m_cornersOfTheMark > 0 && corners.hero > m_cornersOfTheMark + kCornersOfTheCross ? 1 : 0;
        if (const auto chosen = m_program.Tools().Shell().Choice().Current()) {
            const auto cell = mu::maptool::ChosenCellOf(chosen->value, m_program.Tools().Opening().Asked());
            m_seen.withChosenCell += cell ? 1 : 0;
            m_seen.withChosenObject += cell ? 0 : 1;
        }
        const mu::rules::HeroWalk* const walk = m_client != nullptr ? m_client->WalkOfHero() : nullptr;
        const std::optional<GridCell> target = walk != nullptr ? walk->Target() : std::nullopt;
        if (!target) {
            return;
        }
        if (*target == mu::world::GridCellOf(walking_session::kStanderCell)) {
            ++m_seen.orderedToAMark;
        } else if (std::ranges::count(walking_session::kRound, *target) == 0) {
            ++m_seen.orderedToACell;
        }
    }

    // The program owns it; null without a session.
    const mu::online::OnlineClient* m_client;
    ProgramInMemory m_program;
    std::vector<Act> m_acts;
    std::size_t m_requestsInARound;
    std::function<std::uint64_t()> m_countRequests;
    std::uint64_t m_requests = 0;
    // The frames since the last request.
    int m_framesSince = 0;
    std::size_t m_nextAct = 0;
    bool m_isPressed = false;
    // The frame before.
    PartsOfFrame m_parts;
    nexum::render::GroundMovement m_water;
    double m_place = 0.0;
    double m_away = 0.0;
    bool m_wasOverHero = false;
    std::size_t m_cornersOfTheMark = 0;
    walking_session::WalksSeen m_walks;
    SeenOnTheGround m_seen;
};

// Runs the measured frames, and checks that they were good and asked for no memory.
void CheckTheFramesAskForNoMemory(GroundInUse& ground) {
    int failed = 0;
    AllocationTally tally;
    {
        const AllocationCounter counter;
        failed = ground.Run(kMeasuredFrames);
        tally = counter.Tally();
    }
    // On Linux and macOS, a failure also says where the first requests came from.
    const std::string origins = frame_allocations::DescribeCountedRequests();
    CHECK(failed == 0);
    CHECK_MESSAGE(tally.requests == 0, tally.requests, " requests for memory (", tally.bytes, " bytes) in ",
                  kMeasuredFrames, " frames\n", origins);
}

// Each of the measured frames drew the tools over a ground with its water farther, and in some of them the
// person moved the camera, and parts of the ground came and went.
void CheckTheGroundMoved(GroundInUse& ground, const GroundInUse::Largest& warm) {
    map_app_frames::CheckEveryFrameDrewTheTool(ground.Program(), kMeasuredFrames);
    const SeenOnTheGround& seen = ground.Seen();
    CHECK(seen.withGround == kMeasuredFrames);
    CHECK(seen.waterMoved == kMeasuredFrames);
    CHECK(seen.partCame > 20);
    CHECK(seen.partWent > 20);
    CHECK(seen.mostParts <= warm.parts);
    CHECK(seen.zoomed > 20);
    CHECK(seen.dragged > 0);
    CHECK(seen.withPointedCell > kMeasuredFrames / 2);
    CHECK(seen.withChosenCell > 10);
    CHECK(seen.rounds >= 1);

    // The water that moved is in the picture, which is otherwise the same.
    const nexum::core::Image last = ground.Program().PictureWithTheWaterAfter(Seconds{0.0});
    CHECK(ground.Program().PictureWithTheWaterAfter(Seconds{0.0}) == last);
    CHECK_FALSE(ground.Program().PictureWithTheWaterAfter(Seconds{5.0}) == last);
}

// What the panels show after the frames.
void CheckTheText(ProgramInMemory& program, std::initializer_list<std::string_view> parts) {
    const std::string text = viewer_shell::TextShownBy(program.Tools().Shell(), program.Size());
    for (const std::string_view part : parts) {
        CAPTURE(part);
        CHECK(viewer_shell::Shows(text, part));
    }
}

// What the person does in each cycle of the answers of the server.
[[nodiscard]] std::vector<Act> ActsInASession() {
    Acts acts;
    // The camera goes with the character again.
    acts.From(0, 5);
    acts.Click(Place::FollowButton);
    // Another cell, in the middle of a request.
    acts.From(walking_session::kClickedRequest, 5);
    acts.Click(Place::LeftOfTheGround, MouseButton::Right);
    // The ten seconds of the request without an answer, with the character standing: the wheel, a cell, a
    // drag, and the line of whoever stands, which takes the camera there.
    acts.From(walking_session::kUnansweredRequest, 30);
    AddZoom(acts);
    acts.Click(Place::LeftOfTheGround);
    acts.Drag(Place::RightOfTheGround, Place::LeftOfTheGround);
    acts.Click(Place::LineOfStander);
    // The character goes to the cell of the one whose mark is in the middle, and stops beside it.
    acts.From(8, 5);
    acts.Click(Place::MiddleOfTheGround, MouseButton::Right);
    return acts.Take();
}

} // namespace

TEST_CASE(
    "[0010-CA-22] after two cycles of warm-up, 1000 frames of the map tool of MuClient on the ground in "
    "3D, with the camera, the water, the character and the others moving in a live session that is "
    "recorded, ask for no memory") {
    walking_session::WalkLogSink sink;
    nexum::debug::Logger log(sink);
    mu::recording::Recorder recorder = measured_frames::MakeRecorder(log);
    auto transport = std::make_unique<walking_session::WalkingServer>(kCrowd);
    const walking_session::WalkingServer& server = *transport;
    mu::app::OnlineParts parts;
    parts.transport = std::move(transport);
    parts.server = std::make_unique<mu::online::LiveServer>(measured_frames::TestOptions(), *parts.transport,
                                                            log, &recorder);
    parts.client = std::make_unique<mu::online::OnlineClient>(*parts.server, log, std::nullopt);
    const mu::online::OnlineClient& client = *parts.client;
    GroundInUse ground(
        "ground_live", std::move(parts), ActsInASession(), kAnswers.size(),
        [&server] { return server.Requests(); }, log);
    const GroundInUse::Largest warm = ground.WarmUp();

    const std::uint64_t requestsBefore = server.Requests();
    const std::uint32_t commandsBefore = recorder.Commands();
    const std::uint32_t correctionsBefore = client.CorrectionsOfHero();
    CheckTheFramesAskForNoMemory(ground);

    // Everybody walked, and the server answered in each of its ways.
    walking_session::CheckEverybodyWalked(ground.Walks());
    CHECK(ground.Walks().longestWay <= warm.way);
    CHECK(server.Requests() - requestsBefore >= kAnswers.size());
    CHECK(recorder.Commands() - commandsBefore == server.Requests() - requestsBefore);
    CHECK(client.CorrectionsOfHero() > correctionsBefore);

    CheckTheGroundMoved(ground, warm);
    // The marks were over the ground in every frame, with the way, and the clicks on it gave their orders.
    const SeenOnTheGround& seen = ground.Seen();
    CHECK(seen.followedTheWalk > kMeasuredFrames / 5);
    CHECK(seen.withMarks == kMeasuredFrames);
    CHECK(seen.withWay > kMeasuredFrames / 3);
    CHECK(seen.withWay == seen.hadWay);
    CHECK(seen.withChosenObject > 50);
    CHECK(seen.orderedToACell > 5);
    CHECK(seen.orderedToAMark > 5);
    CheckTheText(ground.Program(),
                 {"Sessão: no mundo", "em célula sem chão ou de altura especial, sem marca.",
                  "O servidor corrigiu a posição do personagem", "O servidor não respondeu a"});
}

TEST_CASE(
    "[0010-CA-22] after two rounds of the person as warm-up, 1000 frames of the map tool of MuClient on "
    "the ground in 3D, without a session, with the camera and the water moving, ask for no memory") {
    measured_frames::CountingLogSink sink;
    nexum::debug::Logger log(sink);
    Acts acts;
    acts.From(0, 0);
    AddZoom(acts);
    acts.Click(Place::LeftOfTheGround);
    // There is nobody to walk, and the panel says so.
    acts.Click(Place::MiddleOfTheGround, MouseButton::Right);
    // Away from where the camera was, and back.
    for (int drag = 0; drag < 3; ++drag) {
        acts.Drag(Place::RightOfTheGround, Place::LeftOfTheGround);
    }
    for (int drag = 0; drag < 3; ++drag) {
        acts.Drag(Place::LeftOfTheGround, Place::RightOfTheGround);
    }
    const int roundFrames = acts.End();
    GroundInUse ground(
        "ground_alone", mu::app::OnlineParts{}, acts.Take(), 1,
        [roundFrames, frame = 0]() mutable {
            return static_cast<std::uint64_t>(1 + (frame++ / roundFrames));
        },
        log);
    const GroundInUse::Largest warm = ground.WarmUp();
    CheckTheFramesAskForNoMemory(ground);
    CheckTheGroundMoved(ground, warm);
    const SeenOnTheGround& seen = ground.Seen();
    CHECK(seen.dragged > 20);
    CHECK(seen.withMarks == 0);
    CheckTheText(ground.Program(), {"O personagem não anda: não há uma sessão.", "World1, grade 1"});
}
