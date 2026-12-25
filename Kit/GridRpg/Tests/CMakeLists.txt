nexum_add_tests(nexum_gridrpg_tests
    SOURCES
        AttributeGridTest.cpp
        KitIdentityTest.cpp
        OccupancyGridTest.cpp
        PathFinderTest.cpp
    DEPS Nexum::GridRpg)

# CA-08 of slice 9: the search for a path asks for no memory after its finder is created. A test program of its own,
# because the allocation counter replaces the global allocation functions of C++ for the whole program that links it
# (tests/architecture/frame_allocations).
nexum_add_tests(nexum_gridrpg_allocation_tests
    SOURCES PathFinderAllocationTest.cpp
    DEPS Nexum::GridRpg nexum_test_allocation_counter)
