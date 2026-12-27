// CA-17 of slice 9 (INV-13): the frames of MuClient with the map tool, whole, ask for no memory while the
// character and more than two hundred others walk in them, in a live session that is recorded and in the
// replay of one. The program is the one of MapAppFrameAllocationTest.cpp (MapAppFrames.hpp), and the session,
// the one of WalkingSession.hpp, with each answer that the server may give. In the live one, the character
// goes around the points of --walk, and a person sends it elsewhere with the right button, on a cell and on
// the mark of somebody, and looks at whoever walks in the Inspector.
//
// What the frames ask for once is in the warm-up, two whole cycles of the answers of the server: the notices
// of the panel Map, the first way and the first cross, and the longest way, for which the lists of ImGui
// grow. The tests check that no way of the measured frames was longer.
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "AllocationCounter.hpp"
#include "Mu/App/ClientOptions.hpp"
#include "Mu/MapTool/AroundPanel.hpp"
#include "Mu/MapTool/MapChoice.hpp"
#include "Mu/MapTool/MapLayers.hpp"
#include "Mu/MapTool/MapTools.hpp"
#include "Mu/Online/LiveServer.hpp"
#include "Mu/Online/OnlineClient.hpp"
#include "Mu/Online/ReplayServer.hpp"
#include "Mu/Online/ServerAdapter.hpp"
#include "Mu/Recording/Recorder.hpp"
#include "Mu/Recording/Recording.hpp"
#include "Mu/Rules/HeroWalk.hpp"
#include "Mu/Rules/WalkNumbers.hpp"
#include "Mu/Session/Session.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Movement/PredictedWalk.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Platform/Input.hpp"

#include "ClientSession.hpp"
#include "MapAppFrames.hpp"
#include "MapTestCache.hpp"
#include "MapWithWalks.hpp"
#include "MeasuredFrames.hpp"
#include "ViewerShell.hpp"
#include "WalkingSession.hpp"

namespace {

using frame_allocations::AllocationCounter;
using frame_allocations::AllocationTally;
using map_app_frames::ProgramInMemory;
using measured_frames::kMeasuredFrames;
using mu::online::ServerState;
using nexum::core::Vec2;
using nexum::platform::EventKind;
using nexum::platform::MouseButton;
using walking_session::kAnswers;

// Where an event of the person happens.
enum class Place : std::uint8_t {
    // Six cells to the left of the character and three below it, while the map follows it.
    BesideTheCharacter,
    // The middle of the map, where whoever was chosen by its line is.
    MiddleOfTheMap,
    // In the panel Around, the lines of the two other players, the first ones of the list, and the key that
    // follows the character.
    LineOfVisitor,
    LineOfStander,
    FollowKey,
};

// A click of the person: its events go in three frames, because ImGui takes each one at the start of its next
// frame, from this many frames after the request with this place in the cycle.
struct Click {
    std::size_t request = 0;
    int frame = 0;
    Place place = Place::MiddleOfTheMap;
    MouseButton button = MouseButton::Left;
};

// What the person does in each cycle of the answers. The clicks that do not order the character are in the
// ten seconds of the request without an answer, or do not matter to it.
constexpr std::array kClicks{
    // The map follows the character again. In the first cycle it still does, and there is no such click.
    Click{.request = 0, .frame = 5, .place = Place::FollowKey},
    // Another cell, in the middle of a request. In the session of the replay, the player did it a little
    // later.
    Click{.request = walking_session::kClickedRequest,
          .frame = 5,
          .place = Place::BesideTheCharacter,
          .button = MouseButton::Right},
    // The Inspector shows whoever walks, and then whoever stands, who goes to the middle of the map.
    Click{.request = walking_session::kUnansweredRequest, .frame = 20, .place = Place::LineOfVisitor},
    Click{.request = walking_session::kUnansweredRequest, .frame = 100, .place = Place::LineOfStander},
    // The character goes to the cell of that one, and stops beside it.
    Click{.request = 8, .frame = 5, .place = Place::MiddleOfTheMap, .button = MouseButton::Right},
};

// The corners that ImGui gives the cross: two for each end of its two lines, as for each point of the way.
constexpr std::size_t kCornersOfTheCross = 8;

// What the tool showed in the frames, in plain numbers, so that counting asks for no memory.
struct SeenInTheTool {
    // The frames with the way of the character drawn, by the corners of its color over the map: more than the
    // ones of its mark and of the cross of its order together.
    int withWay = 0;
    // Those with the Inspector on the one who walks.
    int withVisitor = 0;
    // The clicks that ended.
    std::size_t clicks = 0;
};

// MuClient with the map tool, the session of `parts` and the person who clicks. `requests` counts the
// requests to walk of the session so far, those that left or those that were repeated.
class ToolWithWalks {
public:
    ToolWithWalks(std::string_view name, mu::app::OnlineParts parts,
                  std::vector<nexum::gridrpg::GridCell> walkPoints, std::function<std::uint64_t()> requests,
                  nexum::debug::Logger& log)
        : m_program(name, OptionsWith(std::move(walkPoints)), FilesOfTheMap(), std::move(parts), log),
          m_countRequests(std::move(requests)) {}

    [[nodiscard]] ProgramInMemory& Program() noexcept { return m_program; }
    [[nodiscard]] const mu::online::OnlineClient& Client() const noexcept { return m_program.Client(); }
    [[nodiscard]] const walking_session::WalksSeen& Walks() const noexcept { return m_walks; }
    [[nodiscard]] const SeenInTheTool& Seen() const noexcept { return m_seen; }

    // Opens the map, and runs the two cycles of the warm-up, with the GPU without work between them, as in
    // the other tests of the tools (MapAppFrameAllocationTest.cpp). Then it starts to count again, and gives
    // the longest way of the warm-up.
    [[nodiscard]] std::size_t WarmUp() {
        m_program.OpenTheMap();
        REQUIRE_FALSE(m_program.Client().NeedsMapOfHero());
        RunUntil(kAnswers.size() + 1);
        REQUIRE(m_program.WaitForIdle());
        RunUntil((2 * kAnswers.size()) + 1);
        REQUIRE(m_seen.clicks >= (2 * kClicks.size()) - 1);
        const std::size_t longest = m_walks.longestWay;
        m_walks = {};
        m_seen = {};
        m_program.ForgetCounts();
        return longest;
    }

    // Runs `count` whole frames, with the clicks, and returns how many failed.
    [[nodiscard]] int Run(int count) {
        int failed = 0;
        for (int frame = 0; frame < count; ++frame) {
            const bool clicked = FollowTheClicks();
            const bool framed = m_program.Frame();
            failed += clicked && framed ? 0 : 1;
            m_walks.Look(m_program.Client());
            LookAtTheTool();
        }
        return failed;
    }

private:
    [[nodiscard]] static mu::app::ClientOptions OptionsWith(std::vector<nexum::gridrpg::GridCell> points) {
        mu::app::ClientOptions options;
        options.walkPoints = std::move(points);
        return options;
    }

    [[nodiscard]] static std::vector<map_test_cache::CacheFile> FilesOfTheMap() {
        std::vector<map_test_cache::CacheFile> files;
        files.push_back(map_test_cache::IndexFile({{nexum::assets::CacheResultKind::CellField,
                                                    map_test_cache::PathOf(map_with_walks::kLorencia)}}));
        files.push_back(map_with_walks::FileOf(map_with_walks::kLorencia, walking_session::Map()));
        return files;
    }

    // Frames until the session had this many requests: a cycle takes about 800.
    void RunUntil(std::size_t requests) {
        constexpr int kMostFrames = 2500;
        int frames = 0;
        while (m_countRequests() < requests) {
            REQUIRE(frames < kMostFrames);
            REQUIRE(Run(1) == 0);
            ++frames;
        }
    }

    // Gives the window the event of the person for this frame, if there is one, and says whether its place
    // was on the screen and the program goes on.
    [[nodiscard]] bool FollowTheClicks() {
        const std::uint64_t requests = m_countRequests();
        m_framesSince = requests == m_requests ? m_framesSince + 1 : 0;
        m_requests = requests;
        const Click& click = kClicks[m_nextClick];
        const bool isDue =
            requests > 0 && (requests - 1) % kAnswers.size() == click.request && m_framesSince >= click.frame;
        if (m_nextEvent == 0 && !isDue) {
            return true;
        }
        // The place is the one of the first event: the view may move meanwhile.
        if (m_nextEvent == 0) {
            const std::optional<Vec2> place = At(click.place);
            if (!place) {
                return false;
            }
            m_pointer = *place;
        }
        constexpr std::array kEvents{EventKind::PointerMoved, EventKind::MouseButtonPressed,
                                     EventKind::MouseButtonReleased};
        const bool goesOn = m_program.Give(kEvents[m_nextEvent], m_pointer, click.button);
        m_nextEvent = (m_nextEvent + 1) % kEvents.size();
        if (m_nextEvent == 0) {
            m_nextClick = (m_nextClick + 1) % kClicks.size();
            ++m_seen.clicks;
        }
        return goesOn;
    }

    [[nodiscard]] std::optional<Vec2> At(Place place) const {
        const mu::maptool::AroundPanel& around = m_program.Tools().Around();
        switch (place) {
        case Place::BesideTheCharacter: {
            const std::optional<Vec2> middle = MiddleOfTheMap();
            return middle ? std::optional(*middle + Vec2{-6.0F * map_with_walks::kPixels,
                                                         3.0F * map_with_walks::kPixels})
                          : std::nullopt;
        }
        case Place::MiddleOfTheMap:
            return MiddleOfTheMap();
        case Place::LineOfVisitor:
            return around.LineMiddle(walking_session::kVisitor);
        case Place::LineOfStander:
            return around.LineMiddle(walking_session::kStander);
        case Place::FollowKey:
            return around.FollowKeyMiddle();
        }
        return std::nullopt;
    }

    // The list of what ImGui drew in the window of the panel Map in the last frame.
    [[nodiscard]] static const ImDrawList* ListOfTheMap() {
        if (const ImDrawData* const drawData = ImGui::GetDrawData(); drawData != nullptr) {
            for (const ImDrawList* const list : drawData->CmdLists) {
                if (list->_OwnerName != nullptr && std::string_view(list->_OwnerName).ends_with("###Map")) {
                    return list;
                }
            }
        }
        return nullptr;
    }

    // The middle of the area of the map: the one that clips the command of its list that draws the most, with
    // the marks.
    [[nodiscard]] static std::optional<Vec2> MiddleOfTheMap() {
        const ImDrawList* const list = ListOfTheMap();
        if (list == nullptr || list->CmdBuffer.empty()) {
            return std::nullopt;
        }
        const ImDrawCmd& most = *std::ranges::max_element(list->CmdBuffer, {}, &ImDrawCmd::ElemCount);
        return Vec2{(most.ClipRect.x + most.ClipRect.z) / 2.0F, (most.ClipRect.y + most.ClipRect.w) / 2.0F};
    }

    // What the panels showed in the last frame.
    void LookAtTheTool() {
        const ImDrawList* const list = ListOfTheMap();
        std::size_t corners = 0;
        if (list != nullptr) {
            const nexum::core::Rgba8 hero = mu::maptool::kHeroMarkColor;
            const ImU32 color = IM_COL32(hero.r, hero.g, hero.b, hero.a);
            corners = static_cast<std::size_t>(std::ranges::count(list->VtxBuffer, color, &ImDrawVert::col));
        }
        // Only its mark, before the first way.
        m_cornersOfTheMark = m_cornersOfTheMark == 0 ? corners : std::min(m_cornersOfTheMark, corners);
        m_seen.withWay += corners > m_cornersOfTheMark + kCornersOfTheCross ? 1 : 0;
        const auto chosen = m_program.Tools().Shell().Choice().Current();
        const bool isVisitor =
            chosen && chosen->value == mu::maptool::ValueOfObject(walking_session::kVisitor);
        m_seen.withVisitor += isVisitor ? 1 : 0;
    }

    ProgramInMemory m_program;
    std::function<std::uint64_t()> m_countRequests;
    std::uint64_t m_requests = 0;
    // The frames since the last request.
    int m_framesSince = 0;
    std::size_t m_nextClick = 1;
    std::size_t m_nextEvent = 0;
    Vec2 m_pointer{0.0F, 0.0F};
    std::size_t m_cornersOfTheMark = 0;
    walking_session::WalksSeen m_walks;
    SeenInTheTool m_seen;
};

// What the panels show after the frames.
void CheckTheText(ToolWithWalks& tool, std::initializer_list<std::string_view> parts) {
    ProgramInMemory& program = tool.Program();
    const std::string text = viewer_shell::TextShownBy(program.Tools().Shell(), program.Size());
    for (const std::string_view part : parts) {
        CAPTURE(part);
        CHECK(viewer_shell::Shows(text, part));
    }
}

} // namespace

TEST_CASE("[0009-CA-17] after two cycles of warm-up, 1000 frames of the map tool of MuClient, with the "
          "character and the others walking in a live session that is recorded, ask for no memory") {
    walking_session::WalkLogSink sink;
    nexum::debug::Logger log(sink);
    mu::recording::Recorder recorder = measured_frames::MakeRecorder(log);
    auto transport = std::make_unique<walking_session::WalkingServer>();
    const walking_session::WalkingServer& server = *transport;
    mu::app::OnlineParts parts;
    parts.transport = std::move(transport);
    parts.server = std::make_unique<mu::online::LiveServer>(measured_frames::TestOptions(), *parts.transport,
                                                            log, &recorder);
    parts.client = std::make_unique<mu::online::OnlineClient>(*parts.server, log, std::nullopt);
    ToolWithWalks tool(
        "walks_live", std::move(parts), {walking_session::kRound.begin(), walking_session::kRound.end()},
        [&server] { return server.Requests(); }, log);
    const std::size_t longestWarm = tool.WarmUp();

    const nexum::gridrpg::RequestCounts before = tool.Client().WalkOfHero()->Counts();
    const std::uint32_t correctionsBefore = tool.Client().CorrectionsOfHero();
    const std::uint64_t requestsBefore = server.Requests();
    const std::uint32_t commandsBefore = recorder.Commands();
    const std::uint64_t gaveUpBefore = sink.GaveUp();
    const std::uint64_t missedBefore = sink.Missed();
    int failed = 0;
    AllocationTally tally;
    {
        const AllocationCounter counter;
        failed = tool.Run(kMeasuredFrames);
        tally = counter.Tally();
    }

    // On Linux and macOS, a failure also says where the first requests came from.
    const std::string origins = frame_allocations::DescribeCountedRequests();
    CHECK(failed == 0);
    CHECK_MESSAGE(tally.requests == 0, tally.requests, " requests for memory (", tally.bytes, " bytes) in ",
                  kMeasuredFrames, " frames\n", origins);

    // Everybody walked, and the server answered in each of its ways.
    walking_session::CheckEverybodyWalked(tool.Walks());
    CHECK(tool.Walks().heroOrdered > kMeasuredFrames / 3);
    CHECK(tool.Walks().longestWay > mu::rules::kMostRequestSteps);
    CHECK(tool.Walks().longestWay <= longestWarm);
    const nexum::gridrpg::RequestCounts& after = tool.Client().WalkOfHero()->Counts();
    const std::uint32_t corrections = tool.Client().CorrectionsOfHero() - correctionsBefore;
    CHECK(server.Requests() - requestsBefore >= kAnswers.size());
    CHECK(after.asked - before.asked == server.Requests() - requestsBefore);
    CHECK(after.confirmed - before.confirmed >= 7);
    CHECK(after.shortened > before.shortened);
    CHECK(corrections >= 1);
    // Also the walk that nobody asked for.
    CHECK(after.corrected - before.corrected > corrections);
    CHECK(sink.GaveUp() > gaveUpBefore);
    CHECK(recorder.Commands() - commandsBefore == server.Requests() - requestsBefore);
    CHECK_FALSE(recorder.Full());
    // The round went on, with points that the character did not reach.
    CHECK(sink.Missed() > missedBefore);

    // The tool drew the way, and the person did a whole round of clicks.
    map_app_frames::CheckEveryFrameDrewTheTool(tool.Program(), kMeasuredFrames);
    CHECK(tool.Seen().withWay > kMeasuredFrames / 3);
    CHECK(tool.Seen().withVisitor > 50);
    CHECK(tool.Seen().clicks >= kClicks.size());
    CheckTheText(tool, {"Sessão: no mundo", "O servidor corrigiu a posição do personagem",
                        "O servidor não respondeu a"});
}

TEST_CASE("[0009-CA-17] after two cycles of warm-up, 1000 frames of the map tool of MuClient, with the "
          "replay of a session in which the character and the others walk, ask for no memory") {
    walking_session::WalkLogSink sink;
    nexum::debug::Logger log(sink);
    // The warm-up, the measured frames and some more.
    const mu::recording::Recording recorded = walking_session::RecordWalks(log, kMeasuredFrames + 2000);
    mu::app::OnlineParts parts;
    auto replay = std::make_unique<mu::online::ReplayServer>(recorded, log);
    const mu::online::ReplayServer& server = *replay;
    parts.server = std::move(replay);
    parts.client = std::make_unique<mu::online::OnlineClient>(*parts.server, log, std::nullopt);
    ToolWithWalks tool(
        "walks_replayed", std::move(parts), {}, [&server] { return std::uint64_t{server.Commands()}; }, log);
    const std::size_t longestWarm = tool.WarmUp();

    const std::size_t commandsBefore = server.Commands();
    const std::uint32_t correctionsBefore = tool.Client().CorrectionsOfHero();
    int failed = 0;
    AllocationTally tally;
    {
        const AllocationCounter counter;
        failed = tool.Run(kMeasuredFrames);
        tally = counter.Tally();
    }

    const std::string origins = frame_allocations::DescribeCountedRequests();
    CHECK(failed == 0);
    CHECK_MESSAGE(tally.requests == 0, tally.requests, " requests for memory (", tally.bytes, " bytes) in ",
                  kMeasuredFrames, " frames\n", origins);

    // The replay is still in the middle of the recording, without a difference, and the character repeated a
    // whole cycle of requests.
    CHECK(server.Status().state == ServerState::InWorld);
    CHECK(server.Commands() - commandsBefore >= kAnswers.size());
    CHECK(tool.Client().CorrectionsOfHero() > correctionsBefore);
    walking_session::CheckEverybodyWalked(tool.Walks());
    CHECK(tool.Walks().heroOrdered == 0);
    CHECK(tool.Walks().longestWay <= longestWarm);

    // The tool drew the way, and the clicks to walk were refused.
    map_app_frames::CheckEveryFrameDrewTheTool(tool.Program(), kMeasuredFrames);
    CHECK(tool.Seen().withWay > kMeasuredFrames / 3);
    CHECK(tool.Seen().withVisitor > 50);
    CHECK(tool.Seen().clicks >= kClicks.size());
    CheckTheText(tool, {"Sessão: no mundo", "O servidor corrigiu a posição do personagem",
                        "O personagem não anda com o clique num replay: ele repete a gravação."});
}
