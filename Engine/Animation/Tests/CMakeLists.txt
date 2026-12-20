# The animations of slice 4: the pose of one key, with the vectors of the knowledge center, and the skeleton that
# places the bones (CA-09); the advance at each tick (CA-10); the displayed pose and the palette of bones (CA-11).
# The pose of one key came from the importer with its tests, which keep proving CA-07 and CA-13 of slice 3. Slice
# 6 adds the part that fits a skeleton, and each refusal with its reason (CA-07).
nexum_add_tests(nexum_animation_tests
    SOURCES
        BonePaletteTest.cpp
        DisplayedPoseTest.cpp
        FrameAdvanceTest.cpp
        KeyPoseTest.cpp
        PartFitTest.cpp
        SkeletonTest.cpp
    DEPS Nexum::Animation)
