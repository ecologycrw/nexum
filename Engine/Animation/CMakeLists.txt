# The animations of the engine (IV.10 of the reference spec): the skeleton of a model of the cache and the pose of one
# key, which came from the importer (TD-0043). The module reads the bones and the clips of the model of Engine/Assets
# and knows nothing of any game (INV-03).
nexum_add_library(nexum_animation
    ALIAS Nexum::Animation
    SOURCES
        Private/FrameAdvance.cpp
        Private/KeyPose.cpp
        Private/Skeleton.cpp
    PUBLIC_DEPS Nexum::Assets Nexum::Core)

add_subdirectory(Tests)
