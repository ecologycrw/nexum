# The MU module: everything that belongs to MU and to the OpenMU server (docs/adr/0002-tres-camadas.md).
# The areas of the spec (Protocol, Session, Translate, Rules...) become subfolders of Public/Mu and Private.
# Foundation holds the first screen of the client, which stays until the world of M3 replaces it (TD-0014 in
# docs/TECH_DEBT.md).
nexum_add_library(MuOnline
    SOURCES
        Private/App/ClientOptions.cpp
        Private/Assets/CacheNames.cpp
        Private/Assets/MeshDrawing.cpp
        Private/CellText.cpp
        Private/Characters/CharactersData.cpp
        Private/Characters/FigureStates.cpp
        Private/Characters/MonsterDrawing.cpp
        Private/Foundation/FoundationScene.cpp
        Private/Foundation/FoundationScreen.cpp
        Private/Foundation/ProcessorTimes.cpp
        Private/Foundation/ProofScene.cpp
        Private/Foundation/RunTotals.cpp
        Private/Foundation/TickReportText.cpp
        Private/Foundation/TickReports.cpp
        Private/Ground/CameraTarget.cpp
        Private/Ground/GroundCells.cpp
        Private/Ground/GroundLight.cpp
        Private/Ground/GroundLoading.cpp
        Private/Ground/GroundScene.cpp
        Private/Ground/GroundTextures.cpp
        Private/Ground/GroundVertices.cpp
        Private/Ground/GroundWater.cpp
        Private/ModuleIdentity.cpp
        Private/Online/LiveServer.cpp
        Private/Online/NetworkTransport.cpp
        Private/Online/OnlineClient.cpp
        Private/Online/ReplayServer.cpp
        Private/Protocol/CharacterInformation.cpp
        Private/Protocol/Cipher.cpp
        Private/Protocol/ClientCodec.cpp
        Private/Protocol/ExtendedAppearance.cpp
        Private/Protocol/ExtendedItem.cpp
        Private/Protocol/FrameReader.cpp
        Private/Protocol/LoginMessage.cpp
        Private/Protocol/PacketFields.cpp
        Private/Protocol/PacketLog.cpp
        Private/Recording/Recorder.cpp
        Private/Recording/Recording.cpp
        Private/Recording/StateDigest.cpp
        Private/Rules/ClickPath.cpp
        Private/Rules/HeroWalk.cpp
        Private/Rules/WalksInView.cpp
        Private/Session/MessageQueue.cpp
        Private/Session/Ping.cpp
        Private/Session/Session.cpp
        Private/Translate/Translator.cpp
        Private/Translate/WalkMessage.cpp
        Private/World/EventQueue.cpp
        Private/World/MapFolders.cpp
        Private/World/WalkCommand.cpp
        Private/World/WorldEvent.cpp
        Private/World/WorldView.cpp
    PUBLIC_DEPS Nexum::Animation Nexum::Assets Nexum::Core Nexum::Debug Nexum::Jobs Nexum::Net Nexum::Render
        Nexum::Time Nexum::GridRpg
    PRIVATE_DEPS Nexum::Platform)

# The model viewer of the authoring mode and its capture, with the proof scene (specs/0004-visualizador/plan.md, "O
# visualizador"), only in the development build: the player build never carries it (INV-19). Its panels, such as the
# list of the models of the cache, are panels of the shell of the authoring tools (Engine/Authoring, specs/0005-imgui),
# which also exists only in the development build.
#
# The map tool (specs/0008-mapa-em-2d/plan.md, "A ferramenta do mapa") is there under the same rules: the maps of the
# cache and the opening of one, both read on a worker, the panel that shows it from above, with the marks of the
# objects of the session, the one that lists the maps, the one of the layers of color, the one of the objects around
# the character, the inspectors of a cell and of an object of the view of the world, the character that goes around by
# itself (--walk, slice 9), the tools with all of them, and their capture, with a proof scene of its own. The two proof
# scenes keep their files in memory (Mu/ProofFiles.hpp).
#
# The mark of the authoring mode (CA-19 of slice 4): a text that only the code of the authoring mode has. The model
# viewer writes it in the log when it starts, so the linker keeps it wherever the viewer goes, and a test of MuClient
# (App/CMakeLists.txt, Tests/CheckAuthoringMark.cmake) looks for it in the bytes of each build. Only the development
# build defines NEXUM_AUTHORING_MARK, so code of the player build that used it would not even compile.
set(muonline_authoring_mark "the model viewer of the authoring mode starts")
if(NEXUM_AUTHORING)
    target_sources(MuOnline PRIVATE
        Private/MapTool/AroundPanel.cpp
        Private/MapTool/CellInspector.cpp
        Private/MapTool/GroundCapture.cpp
        Private/MapTool/GroundPanel.cpp
        Private/MapTool/GroundPicture.cpp
        Private/MapTool/GroundView.cpp
        Private/MapTool/HeroOrders.cpp
        Private/MapTool/LayersPanel.cpp
        Private/MapTool/MapCapture.cpp
        Private/MapTool/MapChoice.cpp
        Private/MapTool/MapImage.cpp
        Private/MapTool/MapLayers.cpp
        Private/MapTool/MapList.cpp
        Private/MapTool/MapOpening.cpp
        Private/MapTool/MapPanel.cpp
        Private/MapTool/MapPeople.cpp
        Private/MapTool/MapPointer.cpp
        Private/MapTool/MapsPanel.cpp
        Private/MapTool/MapTools.cpp
        Private/MapTool/MapView.cpp
        Private/MapTool/MarkDrawing.cpp
        Private/MapTool/ObjectInspector.cpp
        Private/MapTool/ObjectMarks.cpp
        Private/MapTool/ObjectNames.cpp
        Private/MapTool/ObjectPlaces.cpp
        Private/MapTool/ProofGround.cpp
        Private/MapTool/ProofMap.cpp
        Private/MapTool/ProofTerrain.cpp
        Private/MapTool/SessionMap.cpp
        Private/MapTool/WalkRound.cpp
        Private/ProofFiles.cpp
        Private/Viewer/AnimationInspector.cpp
        Private/Viewer/AnimationsPanel.cpp
        Private/Viewer/CharacterFigure.cpp
        Private/Viewer/CharactersFile.cpp
        Private/Viewer/CharactersPanel.cpp
        Private/Viewer/ControlsPanel.cpp
        Private/Viewer/FigureOpening.cpp
        Private/Viewer/ModelInspector.cpp
        Private/Viewer/ModelList.cpp
        Private/Viewer/ModelsPanel.cpp
        Private/Viewer/ModelViewer.cpp
        Private/Viewer/MonsterFigure.cpp
        Private/Viewer/MonstersPanel.cpp
        Private/Viewer/ProofPuppet.cpp
        Private/Viewer/ViewerCamera.cpp
        Private/Viewer/ViewerCapture.cpp
        Private/Viewer/ViewerTools.cpp)
    target_link_libraries(MuOnline PUBLIC Nexum::AssetLoading Nexum::Authoring Nexum::Platform)
    target_compile_definitions(MuOnline PRIVATE NEXUM_AUTHORING_MARK="${muonline_authoring_mark}")
endif()

# The code that reads and writes every packet of OpenMU, generated from its XML files (third_party/openmu) at each
# build, into the build folder (docs/adr/0034-packetgen-em-python-no-build.md). Each packet is a header of its own,
# Mu/Protocol/Packets/<File>/<Packet>.hpp, and the code includes only the packets it uses, through the dialect
# (Mu/Protocol/Dialect): no header includes every packet, so a file that reads a few packets never compiles the
# others (proposal P-0016). The enums that every file shares come from CommonEnums.xml.
set(openmu_packets "${CMAKE_SOURCE_DIR}/third_party/openmu")
set(generated_packets "${CMAKE_CURRENT_BINARY_DIR}/Generated")
set(packet_include "Mu/Protocol/Packets")
nexum_generate_packets(
    XML "${openmu_packets}/CommonEnums.xml"
    NAMESPACE mu::protocol::common
    OUTPUT_DIR "${generated_packets}"
    INCLUDE_DIR "${packet_include}/Common"
    HEADERS_VARIABLE common_headers)
set(generated_headers ${common_headers})
set(generated_tests "")
# Each file of packets: its name in third_party/openmu, its namespace and the files whose enum values it names.
foreach(packets IN ITEMS "ConnectServer;connect;" "ClientToServer;client;ServerToClient" "ServerToClient;server;ClientToServer"
                         "ChatServer;chat;")
    list(GET packets 0 file)
    list(GET packets 1 namespace)
    list(GET packets 2 peer)
    set(peers "")
    if(peer)
        set(peers "${openmu_packets}/${peer}Packets.xml")
    endif()
    nexum_generate_packets(
        XML "${openmu_packets}/${file}Packets.xml"
        NAMESPACE "mu::protocol::${namespace}"
        OUTPUT_DIR "${generated_packets}"
        INCLUDE_DIR "${packet_include}/${file}"
        TESTS_PREFIX "Tests/${file}PacketsTest"
        COMMON "${openmu_packets}/CommonEnums.xml"
        COMMON_NAMESPACE mu::protocol::common
        COMMON_INCLUDE "${packet_include}/Common/Types.hpp"
        PEERS ${peers}
        HEADERS_VARIABLE headers
        TESTS_VARIABLE tests)
    list(APPEND generated_headers ${headers})
    list(APPEND generated_tests ${tests})
endforeach()
# The rules of a generated file belong to a target of this folder; the tests in Tests/ wait for the same target.
add_custom_target(muonline_packets DEPENDS ${generated_headers} ${generated_tests})
add_dependencies(MuOnline muonline_packets)
target_include_directories(MuOnline PUBLIC "${generated_packets}")

add_subdirectory(Tests)
add_subdirectory(App)
