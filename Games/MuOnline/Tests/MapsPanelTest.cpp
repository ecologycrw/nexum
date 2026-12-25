// The panel Maps of the map tool (CA-13 of slice 8, the part of the list), in a shell with the panels Map,
// Maps and Layers, drawn by the GPU (MapShell.hpp) over a cache that the tests write: the maps in the order
// of their numbers; a click on one, as the platform would send it, which opens it without a frame waiting for
// the worker, and the mark on its line; that nothing else that a person does opens one; each cache with a
// problem, with the reason; and only the lines in sight drawn. What the panels show is read from the text of
// ImGui and from the pixels that the GPU drew.
#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/MapTool/MapLayers.hpp"
#include "Mu/MapTool/MapList.hpp"
#include "Mu/MapTool/MapOpening.hpp"
#include "Mu/World/MapAttributes.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Platform/Input.hpp"

#include "MapShell.hpp"
#include "MapTestCache.hpp"
#include "ViewerSetup.hpp"
#include "ViewerShell.hpp"

namespace {

using map_shell::ListOfMaps;
using map_shell::MapShell;
using map_shell::PixelAt;
using map_test_cache::CacheFile;
using map_test_cache::GridFile;
using map_test_cache::PathOf;
using mu::assets::AttributeGridNumbers;
using mu::maptool::AskedMapState;
using nexum::assets::CacheResultKind;
using nexum::core::Rgba8;
using nexum::core::Vec2;
using nexum::platform::EventKind;
using nexum::platform::Key;
using nexum::platform::MouseButton;
using viewer_shell::Shows;

[[nodiscard]] CacheFile IndexOf(const std::vector<AttributeGridNumbers>& maps) {
    std::vector<std::pair<CacheResultKind, std::string>> results;
    results.reserve(maps.size());
    for (const AttributeGridNumbers map : maps) {
        results.emplace_back(CacheResultKind::CellField, PathOf(map));
    }
    return map_test_cache::IndexFile(results);
}

[[nodiscard]] Vec2 MiddleOfLine(const MapShell& tool, std::size_t place) {
    const std::optional<Vec2> middle = tool.maps->LineMiddle(place);
    REQUIRE(middle.has_value());
    return *middle;
}

// The pointer over the middle of the panel Map, where it lights no line of the lists.
void PointAtTheMap(MapShell& tool) {
    tool.PointAt(Vec2{900.0F, 400.0F});
}

// The color of each line of the list, in its middle, which the text does not reach.
[[nodiscard]] std::vector<Rgba8> ColorsOfLines(MapShell& tool, std::size_t count) {
    PointAtTheMap(tool);
    const nexum::core::Image picture = tool.Picture();
    std::vector<Rgba8> colors;
    for (std::size_t place = 0; place < count; ++place) {
        colors.push_back(PixelAt(picture, MiddleOfLine(tool, place)));
    }
    return colors;
}

// The lines whose color is not the one of a line without a mark.
[[nodiscard]] std::vector<std::size_t> MarkedLines(MapShell& tool, std::size_t count, Rgba8 plain) {
    const std::vector<Rgba8> colors = ColorsOfLines(tool, count);
    std::vector<std::size_t> marked;
    for (std::size_t place = 0; place < colors.size(); ++place) {
        if (colors[place] != plain) {
            marked.push_back(place);
        }
    }
    return marked;
}

using Places = std::vector<std::size_t>;

// A map of one cell, with the color of its attribute in the middle of the panel Map.
[[nodiscard]] CacheFile OneCell(AttributeGridNumbers map, std::uint8_t value) {
    return GridFile(map, 1, 1, {value});
}

[[nodiscard]] Rgba8 ColorOfTheCell(MapShell& tool) {
    return PixelAt(tool.Picture(), tool.view.MiddleOf({.x = 0, .y = 0}));
}

[[nodiscard]] Rgba8 ColorOf(std::uint8_t value) {
    return mu::maptool::ColorOfCell(value, mu::maptool::LayersOn{});
}

// Presses a key and lets it go, with a frame for each.
void Strike(MapShell& tool, Key key) {
    nexum::platform::Event event = viewer_setup::KeyEvent(key);
    tool.Give(event);
    event.kind = EventKind::KeyReleased;
    tool.Give(event);
}

void Type(MapShell& tool, std::string_view text) {
    nexum::platform::Event event;
    event.kind = EventKind::TextTyped;
    REQUIRE(text.size() <= event.text.bytes.size());
    std::ranges::copy(text, event.text.bytes.begin());
    event.text.size = static_cast<std::uint8_t>(text.size());
    tool.Give(event);
}

// A button that goes down at one place and up at another one.
void PressAndRelease(MapShell& tool, MouseButton button, Vec2 down, Vec2 up) {
    tool.PointAt(down);
    nexum::platform::Event event = viewer_shell::ButtonAt(EventKind::MouseButtonPressed, down);
    event.button = button;
    tool.Give(event);
    tool.PointAt(up);
    event = viewer_shell::ButtonAt(EventKind::MouseButtonReleased, up);
    event.button = button;
    tool.Give(event);
}

} // namespace

TEST_CASE("[0008-CA-13] the panel Maps lists the maps by the folder and the number, in their order, and a "
          "click opens one and marks its line") {
    // In the index, in no order. In the list: 1, 9, 10, 31 and the state 312 of the 31.
    const std::vector<AttributeGridNumbers> maps{{.folder = 10, .grid = 10},
                                                 {.folder = 31, .grid = 312},
                                                 {.folder = 9, .grid = 9},
                                                 {.folder = 31, .grid = 31},
                                                 {.folder = 1, .grid = 1}};
    constexpr std::size_t kCount = 5;
    MapShell tool({IndexOf(maps), OneCell({.folder = 9, .grid = 9}, mu::world::kWater),
                   OneCell({.folder = 31, .grid = 312}, mu::world::kAction)},
                  ListOfMaps::OfTheCache);
    CHECK(tool.shell->IsPanelOpen("Maps"));
    tool.WaitForTheList();

    const std::string shown = tool.ShownText();
    CHECK(Shows(shown, "5 mapas"));
    std::size_t before = 0;
    for (const char* const line : {"World1, grade 1", "World9, grade 9", "World10, grade 10",
                                   "World31, grade 31", "World31, grade 312"}) {
        CAPTURE(line);
        const std::size_t at = shown.find(line);
        REQUIRE(at != std::string::npos);
        CHECK(at > before);
        before = at;
    }
    // No map was asked for: no line has a mark, and only the index was read.
    const std::vector<Rgba8> plain = ColorsOfLines(tool, kCount);
    CHECK(plain == std::vector<Rgba8>(kCount, plain.front()));
    CHECK(tool.cache.gate.reads == 1);

    tool.Click(MiddleOfLine(tool, 1));
    CHECK(tool.opening.Asked().numbers == AttributeGridNumbers{.folder = 9, .grid = 9});
    tool.WaitForTheMap();
    CHECK(ColorOfTheCell(tool) == ColorOf(mu::world::kWater));
    CHECK(MarkedLines(tool, kCount, plain.front()) == Places{1});

    // A state of a map, with the same folder as another line.
    tool.Click(MiddleOfLine(tool, 4));
    CHECK(tool.opening.Asked().numbers == AttributeGridNumbers{.folder = 31, .grid = 312});
    tool.WaitForTheMap();
    CHECK(ColorOfTheCell(tool) == ColorOf(mu::world::kAction));
    CHECK(MarkedLines(tool, kCount, plain.front()) == Places{4});

    // The map that is open is not read again, and a place that the list does not have changes nothing.
    CHECK(tool.cache.gate.reads == 3);
    tool.Click(MiddleOfLine(tool, 4));
    mu::maptool::MapsPanel other(*tool.list, tool.opening);
    other.Choose(kCount);
    tool.Frame();
    CHECK(tool.opening.Asked().opening == 2);
    CHECK(tool.opening.Asked().state == AskedMapState::Open);
    CHECK(tool.cache.gate.reads == 3);
}

TEST_CASE("[0008-CA-13] the frames go on while the worker reads the map that a click opened") {
    constexpr AttributeGridNumbers kMap{.folder = 1, .grid = 1};
    MapShell tool({IndexOf({kMap, {.folder = 2, .grid = 2}}), OneCell(kMap, mu::world::kSafeZone)},
                  ListOfMaps::OfTheCache, PathOf(kMap));
    tool.WaitForTheList();
    const Rgba8 plain = ColorsOfLines(tool, 2).front();
    tool.Click(MiddleOfLine(tool, 0));
    tool.cache.WaitForTheHeldReading();
    // The worker waits at the gate, which only this test opens, and the frames do not.
    tool.Frames(5);
    CHECK(tool.opening.Asked().state == AskedMapState::Reading);
    CHECK(Shows(tool.ShownText(), "Lendo o mapa..."));
    CHECK(MarkedLines(tool, 2, plain) == Places{0});

    tool.cache.gate.open = true;
    tool.WaitForTheMap();
    CHECK(ColorOfTheCell(tool) == ColorOf(mu::world::kSafeZone));
    CHECK(MarkedLines(tool, 2, plain) == Places{0});
}

TEST_CASE("[0008-CA-13] a grid that is not valid leaves the reason on the screen, and the list opens "
          "another one") {
    constexpr AttributeGridNumbers kBroken{.folder = 1, .grid = 1};
    constexpr AttributeGridNumbers kGood{.folder = 2, .grid = 2};
    CacheFile broken = OneCell(kBroken, 0);
    broken.bytes.front() = std::byte{0};
    MapShell tool({IndexOf({kBroken, kGood}), std::move(broken), OneCell(kGood, mu::world::kWater)},
                  ListOfMaps::OfTheCache);
    tool.WaitForTheList();
    const Rgba8 plain = ColorsOfLines(tool, 2).front();
    for (int time = 1; time <= 2; ++time) {
        CAPTURE(time);
        tool.Click(MiddleOfLine(tool, 0));
        tool.WaitForTheMap();
        const std::string shown = tool.ShownText();
        CHECK(Shows(shown, "O mapa não abriu: the map attributes/world1/terrain1.nxcells is not valid: the "
                           "data does not start with the mark NXCELLS"));
        CHECK(Shows(shown, "2 mapas"));
        CHECK(Shows(shown, "Sem um mapa aberto, não há o que contar."));
        CHECK(MarkedLines(tool, 2, plain) == Places{0});
        // The index, and then the map at each click.
        CHECK(tool.cache.gate.reads == 1 + time);
    }
    tool.Click(MiddleOfLine(tool, 1));
    tool.WaitForTheMap();
    CHECK(ColorOfTheCell(tool) == ColorOf(mu::world::kWater));
    CHECK(MarkedLines(tool, 2, plain) == Places{1});
}

TEST_CASE("[0008-CA-13] while the index is read, and without a map in the list, the panel says so with the "
          "reason, and the tool goes on") {
    const auto check = [](MapShell& tool, const std::string& text, bool importBringsTheMaps) {
        tool.WaitForTheList();
        const std::string shown = tool.ShownText();
        CHECK(Shows(shown, text));
        CHECK(Shows(shown, "Para ter os mapas, importe de novo a pasta do jogo com o muimport, para este "
                           "mesmo cache, e abra a ferramenta outra vez.") == importBringsTheMaps);
        CHECK_FALSE(Shows(shown, "World"));
        CHECK_FALSE(Shows(shown, "Lendo a lista"));
        CHECK(tool.maps->LinesDrawn() == 0);
        // The other panels are there, and a map of the cache still opens.
        CHECK(Shows(shown, "Nenhum mapa aberto."));
        CHECK(Shows(shown, "sem passagem"));
        tool.Open({.folder = 7, .grid = 7});
        CHECK(ColorOfTheCell(tool) == ColorOf(mu::world::kWater));
    };
    const CacheFile map = OneCell({.folder = 7, .grid = 7}, mu::world::kWater);

    SUBCASE("the index is being read") {
        MapShell tool({IndexOf({{.folder = 1, .grid = 1}})}, ListOfMaps::OfTheCache,
                      nexum::assets::kCacheIndexName);
        tool.cache.WaitForTheHeldReading();
        tool.Frames(viewer_shell::kSettledFrames);
        const std::string shown = tool.ShownText();
        CHECK(Shows(shown, "Lendo a lista dos mapas..."));
        CHECK_FALSE(Shows(shown, "World"));
        tool.cache.gate.open = true;
        tool.WaitForTheList();
        const std::string listed = tool.ShownText();
        CHECK(Shows(listed, "1 mapa"));
        CHECK_FALSE(Shows(listed, "1 mapas"));
        CHECK(Shows(listed, "World1, grade 1"));
    }
    SUBCASE("no cache is open") {
        MapShell tool({map}, ListOfMaps::WithoutACache);
        check(tool, "Nenhum cache aberto, e a lista dos mapas vem dele: no cache is open", false);
    }
    SUBCASE("the cache has no map") {
        MapShell tool({map, IndexOf({})}, ListOfMaps::OfTheCache);
        check(tool, "O cache não tem nenhum mapa: cache.nxindex has no attribute grid of a map", true);
    }
    SUBCASE("the index is missing") {
        MapShell tool({map}, ListOfMaps::OfTheCache);
        check(tool,
              "Sem a lista dos mapas: could not read cache.nxindex: the file cache.nxindex does not "
              "exist",
              true);
    }
    SUBCASE("the index is not valid") {
        CacheFile index = IndexOf({{.folder = 1, .grid = 1}});
        index.bytes.front() = std::byte{0};
        MapShell tool({map, std::move(index)}, ListOfMaps::OfTheCache);
        check(tool,
              "Sem a lista dos mapas: cache.nxindex is not valid: the data does not start with the "
              "mark NXCACHE",
              true);
    }
}

TEST_CASE("[0008-CA-13] only a click of the left button on a line opens a map: no key, typed text, turn of "
          "the wheel or pointer that passes does") {
    constexpr AttributeGridNumbers kFirst{.folder = 1, .grid = 1};
    constexpr AttributeGridNumbers kSecond{.folder = 2, .grid = 2};
    constexpr AttributeGridNumbers kThird{.folder = 3, .grid = 3};
    MapShell tool({IndexOf({kFirst, kSecond, kThird}), OneCell(kFirst, mu::world::kWater),
                   OneCell(kSecond, mu::world::kAction), OneCell(kThird, mu::world::kSafeZone)},
                  ListOfMaps::OfTheCache);
    tool.WaitForTheList();
    // The click gives the list the focus of the keys, too.
    tool.Click(MiddleOfLine(tool, 0));
    tool.WaitForTheMap();
    const auto stays = [&tool, kFirst] {
        return tool.opening.Asked().opening == 1 && tool.opening.Asked().numbers == kFirst;
    };
    REQUIRE(stays());
    const Vec2 second = MiddleOfLine(tool, 1);
    const Vec2 third = MiddleOfLine(tool, 2);
    constexpr Vec2 kOverTheMap{900.0F, 400.0F};

    SUBCASE("the keys, each one after an arrow, which would move a mark along the list") {
        for (unsigned value = 1; value < 256; ++value) {
            CAPTURE(value);
            Strike(tool, Key::Down);
            Strike(tool, static_cast<Key>(value));
            REQUIRE(stays());
        }
    }
    SUBCASE("the typed text") {
        Type(tool, "World2, grade 2");
        Strike(tool, Key::Return);
        CHECK(stays());
    }
    SUBCASE("the pointer that passes over the lines, and the wheel") {
        tool.PointAt(second);
        tool.PointAt(third);
        tool.TurnWheel(third, -3.0F);
        tool.TurnWheel(second, 3.0F);
        CHECK(stays());
    }
    SUBCASE("a button that goes down on a line and up elsewhere, or the other way around") {
        PressAndRelease(tool, MouseButton::Left, second, kOverTheMap);
        CHECK(stays());
        PressAndRelease(tool, MouseButton::Left, kOverTheMap, second);
        CHECK(stays());
        PressAndRelease(tool, MouseButton::Left, second, third);
        CHECK(stays());
        // What a window gets of the click that brings it to the front: the platform leaves the press out.
        tool.PointAt(second);
        tool.Give(viewer_shell::ButtonAt(EventKind::MouseButtonReleased, second));
        CHECK(stays());
    }
    SUBCASE("the other buttons") {
        for (const MouseButton button :
             {MouseButton::Right, MouseButton::Middle, MouseButton::Back, MouseButton::Forward}) {
            CAPTURE(static_cast<int>(button));
            PressAndRelease(tool, button, second, second);
            CHECK(stays());
        }
    }
    // The list still answers the click.
    tool.Click(MiddleOfLine(tool, 1));
    CHECK(tool.opening.Asked().opening == 2);
    CHECK(tool.opening.Asked().numbers == kSecond);
}

TEST_CASE("[0008-CA-13] a long list draws only the lines in sight, and the wheel reaches the last one") {
    constexpr std::uint32_t kMany = 500;
    std::vector<AttributeGridNumbers> maps;
    for (std::uint32_t number = 1; number <= kMany; ++number) {
        maps.push_back({.folder = number, .grid = number});
    }
    MapShell tool({IndexOf(maps), OneCell({.folder = kMany, .grid = kMany}, mu::world::kWater)},
                  ListOfMaps::OfTheCache);
    tool.WaitForTheList();
    tool.Frame();
    // The panel is less than 480 pixels tall, and a line takes more than 10.
    CHECK(tool.maps->LinesDrawn() > 10);
    CHECK(tool.maps->LinesDrawn() < 48);
    CHECK_FALSE(tool.maps->LineMiddle(kMany - 1).has_value());

    tool.TurnWheel(MiddleOfLine(tool, 0), -1000.0F);
    tool.Frames(2);
    CHECK(tool.maps->LinesDrawn() < 48);
    CHECK_FALSE(tool.maps->LineMiddle(0).has_value());
    tool.Click(MiddleOfLine(tool, kMany - 1));
    CHECK(tool.opening.Asked().numbers == AttributeGridNumbers{.folder = kMany, .grid = kMany});
    tool.WaitForTheMap();
    CHECK(ColorOfTheCell(tool) == ColorOf(mu::world::kWater));
}
