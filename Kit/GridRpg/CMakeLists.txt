# The kit of the genre: what every grid action RPG with an overhead camera and an authoritative server needs.
# It only knows the public interface of the engine, and nothing of a specific game (INV-02, INV-03).
nexum_add_library(nexum_gridrpg
    ALIAS Nexum::GridRpg
    SOURCES
        Private/Camera/AerialCamera.cpp
        Private/Camera/CameraZoom.cpp
        Private/Grid/AttributeGrid.cpp
        Private/Grid/GroundRay.cpp
        Private/Grid/HeightGrid.cpp
        Private/Grid/OccupancyGrid.cpp
        Private/KitIdentity.cpp
        Private/Light/LightGrid.cpp
        Private/Movement/GridWalk.cpp
        Private/Movement/PathFinder.cpp
        Private/Movement/PredictedWalk.cpp
        Private/Terrain/GroundParts.cpp
        Private/Terrain/ViewVolume.cpp
    PUBLIC_DEPS Nexum::Core)

add_subdirectory(Tests)
