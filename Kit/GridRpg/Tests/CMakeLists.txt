nexum_add_tests(nexum_gridrpg_tests
    SOURCES
        AttributeGridTest.cpp
        GridWalkTest.cpp
        KitIdentityTest.cpp
        OccupancyGridTest.cpp
        PathFinderTest.cpp
    DEPS Nexum::GridRpg)

# CA-08 and CA-09 of slice 9: the search for a path and the walk along it ask for no memory after they are created. A
# test program of its own, because the allocation counter replaces the global allocation functions of C++ for the whole
# program that links it (tests/architecture/frame_allocations).
nexum_add_tests(nexum_gridrpg_allocation_tests
    SOURCES
        GridWalkAllocationTest.cpp
        PathFinderAllocationTest.cpp
    DEPS Nexum::GridRpg nexum_test_allocation_counter)
