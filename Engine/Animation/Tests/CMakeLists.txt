# CA-09 of slice 4: the pose of one key, with the vectors of the knowledge center, and the skeleton that places the
# bones. The pose came from the importer with its tests, which keep proving CA-07 and CA-13 of slice 3.
nexum_add_tests(nexum_animation_tests
    SOURCES
        FrameAdvanceTest.cpp
        KeyPoseTest.cpp
        SkeletonTest.cpp
    DEPS Nexum::Animation)
