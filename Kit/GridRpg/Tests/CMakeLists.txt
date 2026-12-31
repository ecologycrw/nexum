nexum_add_tests(nexum_gridrpg_tests
    SOURCES
        AerialCameraTest.cpp
        AttributeGridTest.cpp
        CameraZoomTest.cpp
        GridCellTest.cpp
        GridWalkTest.cpp
        GroundPartsTest.cpp
        GroundRayTest.cpp
        HeightGridTest.cpp
        KitIdentityTest.cpp
        LightGridTest.cpp
        OccupancyGridTest.cpp
        PathFinderTest.cpp
        PredictedWalkTest.cpp
        ViewVolumeTest.cpp
    DEPS Nexum::GridRpg)

# CA-08, CA-09, CA-10 and CA-12 of slice 9: the search for a path, the walk along it, the walk ahead of the server and
# the requests that a replay repeats ask for no memory after they are created. It also helps CA-15 of slice 10: the
# height of a point and the search for the ground under a ray ask for none; and CA-13 of the same slice: nor do the
# camera of a frame, its zoom and the point under the mouse; and CA-14 of it: nor does another rule for the light on the
# slopes; and CA-18 of it: nor does the choice of the parts of the ground that a camera sees. A test program of its own, because the allocation counter replaces the global allocation functions of C++ for
# the whole program that links it (tests/architecture/frame_allocations).
nexum_add_tests(nexum_gridrpg_allocation_tests
    SOURCES
        AerialCameraAllocationTest.cpp
        GridWalkAllocationTest.cpp
        GroundRayAllocationTest.cpp
        LightGridAllocationTest.cpp
        PathFinderAllocationTest.cpp
        PredictedWalkAllocationTest.cpp
        ViewVolumeAllocationTest.cpp
    DEPS Nexum::GridRpg nexum_test_allocation_counter)
