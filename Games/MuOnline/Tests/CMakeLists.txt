# The tests of the foundation screen use the real graphics card, like those of Engine/Render: a hardware one on
# the developer's computer and a software one on the CI machines (specs/0000-fundacao/plan.md).
nexum_add_tests(muonline_tests
    SOURCES
        CacheNamesTest.cpp
        CellTextTest.cpp
        CharactersDataTest.cpp
        CharactersFileTest.cpp
        CipherTest.cpp
        ClickPathTest.cpp
        ClientCodecTest.cpp
        ClientOptionsTest.cpp
        CountTextTest.cpp
        DialectTest.cpp
        DirectionsTest.cpp
        ExtendedAppearanceTest.cpp
        ExtendedItemTest.cpp
        FigureLoopsTest.cpp
        FigureStatesTest.cpp
        FoundationSceneTest.cpp
        FrameReaderTest.cpp
        FoundationScreenTest.cpp
        GroundCameraTest.cpp
        GroundCellsTest.cpp
        GroundDrawingTest.cpp
        GroundHeightsTest.cpp
        GroundLightTest.cpp
        GroundLoadingTest.cpp
        GroundTexturesTest.cpp
        GroundWaterTest.cpp
        HeroWalkTest.cpp
        MapAttributesTest.cpp
        MapFoldersTest.cpp
        MeshDrawingTest.cpp
        MessageQueueTest.cpp
        ModelAnimationTest.cpp
        ModuleIdentityTest.cpp
        NetworkTransportTest.cpp
        OnlineClientTest.cpp
        OnlineWalkTest.cpp
        PacketExamplesTest.cpp
        PacketLogTest.cpp
        PingTest.cpp
        ProcessorTimesTest.cpp
        RecorderTest.cpp
        RecordingTest.cpp
        ReplayServerTest.cpp
        SessionTest.cpp
        StateDigestTest.cpp
        TickReportTextTest.cpp
        TickReportsTest.cpp
        TranslatorTest.cpp
        WalkCommandTest.cpp
        WalkNumbersTest.cpp
        WalksInViewTest.cpp
        WorldViewTest.cpp
    DEPS MuOnline nexum_test_log nexum_test_paths Nexum::NetTestServer)
# CA-15 and CA-18 of slice 4, and CA-10 to CA-13 of slice 5: the model viewer, its commands, its capture, its list of
# models, its panels (Models, Animations and Controls), its inspectors and its tools, which take the input first, only
# in the development build, with the models of the test on a worker and the GPU. The tests of MuClient --authoring
# (App/CMakeLists.txt) read a cache that muonline_viewer_test_cache writes, with the files of ViewerTestCache.hpp,
# which the tests of the list and of the tools mount in memory. CA-04 and CA-08 of slice 6: the data file of the
# characters, which the viewer reads through the VFS, and the opening of the figures, with the queue of their loads;
# and CA-07, CA-08 and CA-10: the character, the model of the player and the 5 parts of a form, with the character of
# the cache of the tests, and the monsters, a monster model or the body of the Skeleton, with the monsters of the
# cache of the tests; the panels Characters and Monsters, clicked as the platform would click them; with CA-08 and
# CA-09, the states of the figures in the panels Animations and Controls; and, with CA-08, the inspectors of a figure.
#
# The window of the authoring tools (slice 8) belongs to MuClient, a program, which no test links: the tests compile
# its sources, with the start of the video and of the GPU and the wait for the next tick, which the windows of MuClient
# share.
if(NEXUM_AUTHORING)
    set(tool_window_folder "${CMAKE_CURRENT_SOURCE_DIR}/../App/Private")
    set(tool_window_sources "${tool_window_folder}/ClientStart.cpp" "${tool_window_folder}/TickWait.cpp"
        "${tool_window_folder}/ToolWindow.cpp")
    # The map tool in that window, the files that it reads, and its session, with the recording and the replay
    # (CA-15 of slice 8).
    set(map_app_sources "${tool_window_folder}/ClientSession.cpp" "${tool_window_folder}/MapApp.cpp"
        "${tool_window_folder}/RecordingTools.cpp" "${tool_window_folder}/ToolFiles.cpp")
    target_sources(muonline_tests PRIVATE TickWaitTest.cpp ToolWindowTest.cpp ${tool_window_sources})
    target_include_directories(muonline_tests PRIVATE "${tool_window_folder}")
    # CA-13 of slice 8: the maps of a cache that the tests write, and the opening of one, read on a worker, the panels
    # of the list and of the layers of color, and the cell that is chosen, with its inspector; CA-12: the colors of the
    # attributes, the view of a map and the panel that shows it; and CA-14: the inspector of an object, the names of the
    # objects, their marks on the map, the map of the session and the panel of the objects around the character, also
    # with the reference recording. The panels are drawn by the GPU and used as the platform would use them.
    target_sources(muonline_tests PRIVATE AroundPanelTest.cpp CellInspectorTest.cpp LayersPanelTest.cpp
        MapChoiceTest.cpp MapLayersTest.cpp MapListTest.cpp MapMarksTest.cpp MapOpeningTest.cpp MapPanelTest.cpp
        MapsPanelTest.cpp MapViewTest.cpp ObjectInspectorTest.cpp ObjectMarksTest.cpp ObjectNamesTest.cpp
        SessionMapTest.cpp)
    # CA-15 and CA-11 of slice 8: the map tool whole, without a session and with one, live, recorded and replayed, and
    # its arrangement beside that of the viewer; and CA-17: its proof scene and the capture of it.
    target_sources(muonline_tests PRIVATE MapCaptureTest.cpp MapSessionTest.cpp MapToolsTest.cpp ${map_app_sources})
    # CA-05 of slice 9: the summary of the times of the frames at the end of the other two windows of MuClient, the
    # foundation screen and the model viewer; the one of the map tool is in MapSessionTest.cpp.
    target_sources(muonline_tests PRIVATE WindowRunSummaryTest.cpp "${tool_window_folder}/FoundationApp.cpp"
        "${tool_window_folder}/ViewerApp.cpp")
    # CA-04 of slice 9: a replay that finds its difference only when the program ends, in the two windows that can
    # have a session.
    target_sources(muonline_tests PRIVATE SessionEndTest.cpp)
    # CA-15 of slice 9: where each object is between two ticks, and what the map tool draws and writes of the walks.
    target_sources(muonline_tests PRIVATE MapWalkTest.cpp ObjectPlacesTest.cpp)
    # CA-14 of slice 9: the clicks of the player that have the character walk, and what the map shows of them; and
    # CA-12: the same clicks in a replay.
    target_sources(muonline_tests PRIVATE MapOrdersTest.cpp)
    # CA-19 and CA-20 of slice 10: the ground in 3D in the map tool, the camera over it and the capture of it; and
    # CA-21: where the cells and the people are over it, and the mouse. In the window of MuClient, the cases are in
    # MapSessionTest.cpp.
    target_sources(muonline_tests PRIVATE GroundCaptureTest.cpp GroundMouseTest.cpp GroundPanelTest.cpp
        GroundPictureTest.cpp GroundViewTest.cpp)
    # CA-23 of slice 10: what the two proof scenes with the ground have; their images are compared in tests/visual.
    target_sources(muonline_tests PRIVATE ProofScenesTest.cpp)
    # CA-16 of slice 9: the character that goes around the points of --walk; in the window of MuClient, the case is in
    # MapSessionTest.cpp.
    target_sources(muonline_tests PRIVATE WalkRoundTest.cpp)
    target_compile_definitions(muonline_tests PRIVATE NEXUM_AUTHORING_ENABLED=1)
    target_sources(muonline_tests PRIVATE FigureOpeningTest.cpp ModelListTest.cpp ModelViewerTest.cpp
        ViewerCameraTest.cpp ViewerCaptureTest.cpp ViewerCharacterTest.cpp ViewerCharactersFileTest.cpp
        ViewerFigureInspectorsTest.cpp ViewerFigurePanelsTest.cpp ViewerFigureStatesTest.cpp
        ViewerInspectorsTest.cpp ViewerMonsterTest.cpp ViewerPanelsTest.cpp ViewerToolsTest.cpp)
    # The tests of the viewer and of the map tool that draw without a window open one device for each file, and not
    # one for each case (P-0077).
    target_sources(muonline_tests PRIVATE GpuOfTestsTest.cpp)
    nexum_add_program(muonline_viewer_test_cache
        SOURCES ViewerCacheWriterTest.cpp
        DEPS MuOnline Nexum::Assets Nexum::Platform)
    # The cache with maps that the tests of MuClient --authoring --map read (App/CMakeLists.txt).
    nexum_add_program(muonline_map_test_cache
        SOURCES MapCacheWriterTest.cpp
        DEPS MuOnline Nexum::Assets Nexum::Platform)
endif()
# CA-07 of slice 2: the reference recording of the local OpenMU 0.10.1, which the replay tests read. CA-04 to
# CA-06 of slice 6: the data file of the characters and of the monsters in the repository, which the tests of the
# file, of the loops of the actions and of the states of the figures read (RepositoryCharacters.hpp).
target_compile_definitions(muonline_tests PRIVATE
    NEXUM_REFERENCE_RECORDING="${CMAKE_CURRENT_SOURCE_DIR}/Recordings/openmu-two-players.mucap"
    NEXUM_CHARACTERS_FILE="${CMAKE_CURRENT_SOURCE_DIR}/../Data/characters.json")

# CA-14 of slice 6: the real cache of MU, which muimport made from the files of the game, against the numbers that
# the knowledge center measured: the 90 parts of the 18 forms of the data file and their bones against player/player,
# the body of the Skeleton, and the keys of the actions of player/player and of the monster models. CA-08 of slice 9:
# the walk of 39 cells that it measured in Lorencia, on the attribute grid of that map. CA-14, CA-15 and CA-24 of slice
# 10: the ground of Lorencia, loaded to the GPU: the corners that the slopes darken, the cell under the mouse at 100
# points of the screen, and the color of a cell beside the bridge. It runs only on the computer of the developer, with
# the folder of the cache in NEXUM_REAL_CACHE (docs/setup/DEV.md); without it, as in the verify and in the CI, the
# program writes that it is skipped, and CTest reports it as skipped, never as passed.
nexum_add_tests(muonline_real_cache_tests
    SOURCES RealCacheTest.cpp RealGroundTest.cpp
    DEPS MuOnline nexum_test_log Nexum::AssetLoading Nexum::Assets Nexum::Platform
    LABELS real-cache)
target_compile_definitions(muonline_real_cache_tests PRIVATE
    NEXUM_CHARACTERS_FILE="${CMAKE_CURRENT_SOURCE_DIR}/../Data/characters.json")
set_tests_properties(muonline_real_cache_tests PROPERTIES SKIP_REGULAR_EXPRESSION "skipped: NEXUM_REAL_CACHE")

# CA-03: for each packet of the OpenMU XML files, a test generated with the code of the packet (Tools/PacketGen):
# the fixed bytes, the length and the refusal of a shorter packet. The tests come in files of a few dozen packets,
# each including only the headers of its packets.
nexum_add_tests(muonline_packet_tests
    SOURCES ${generated_tests}
    DEPS MuOnline)
add_dependencies(muonline_packet_tests muonline_packets)

# CA-09: the frame of the foundation screen never asks for memory (INV-13). It is a test program of its own,
# because the allocation counter replaces the global allocation functions of C++ for the whole program that
# links it (tests/architecture/frame_allocations). CA-02 of slice 7: on Windows, it runs a second time, with
# Vulkan hidden, and checks that its device opened on Direct3D 12 (P-0051).
nexum_add_tests(muonline_frame_allocation_tests
    SOURCES FrameAllocationTest.cpp
    DEPS MuOnline nexum_test_allocation_counter nexum_test_gpu_backend Nexum::NetTestServer)
include("${PROJECT_SOURCE_DIR}/tests/support/Direct3D12Run.cmake")
nexum_add_direct3d12_run(muonline_frame_allocation_tests)
# CA-17 of slice 4: the frames of the model viewer, playing a model, ask for no memory either; and CA-14 of slice
# 5: nor do those of MuClient with the tools of the viewer, which click the panels as the tests of the panels do
# (ViewerShell.hpp); and CA-12 of slice 6: nor with the data of the characters, the six panels and a character or a
# monster of the cache of the tests of the viewer (ViewerTestCache.hpp). The viewer is only in the development build.
# INV-13, since slice 8: nor does what the window of the authoring tools does at every frame around the drawing, nor
# the panels of the map tool; and CA-16 of slice 8: nor does the whole frame of MuClient with the map tool, with a
# replay running in it. CA-17 of slice 9: nor does that frame while the character and the others walk, live and in a
# replay; the same without the tool, also in the build of the player, is in FrameAllocationTest.cpp. CA-22 of slice
# 10: nor does it with the ground in 3D in front, in a live session and without one.
if(NEXUM_AUTHORING)
    target_sources(muonline_frame_allocation_tests PRIVATE GroundFrameAllocationTest.cpp
        MapAppFrameAllocationTest.cpp MapPanelFrameAllocationTest.cpp MapWalkFrameAllocationTest.cpp
        ToolWindowFrameAllocationTest.cpp ViewerFrameAllocationTest.cpp ${map_app_sources} ${tool_window_sources})
    target_include_directories(muonline_frame_allocation_tests PRIVATE "${tool_window_folder}")
    target_compile_definitions(muonline_frame_allocation_tests PRIVATE NEXUM_AUTHORING_ENABLED=1)
    target_link_libraries(muonline_frame_allocation_tests PRIVATE nexum_test_log nexum_test_paths)
endif()

# A fuzz target for each reader of outside data: the frames, the encryption, the item, the appearance and the
# packets the client receives (CA-10 of slice 1), the recording, whose valid cases are also replayed (CA-09
# of slice 2), and the data of the characters and of the monsters (CA-04 of slice 6). The seeds of each run
# here as a test on every system.
foreach(fuzzed IN ITEMS "FrameReader;frame_reader" "Cipher;cipher" "ExtendedItem;extended_item"
                        "ExtendedAppearance;extended_appearance" "DialectPackets;dialect_packets"
                        "Recording;recording" "CharactersData;characters_data")
    list(GET fuzzed 0 reader)
    list(GET fuzzed 1 target)
    nexum_add_fuzz_target(muonline_${target}
        SOURCES ${reader}FuzzTest.cpp
        SEEDS "${CMAKE_CURRENT_SOURCE_DIR}/FuzzSeeds/${reader}"
        DEPS MuOnline)
endforeach()
