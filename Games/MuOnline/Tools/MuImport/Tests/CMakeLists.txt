# CA-05 and CA-06 of slice 3: the map cipher, the opening of the model files and the reading of their body, with the
# vectors of the knowledge center.
nexum_add_tests(muimport_tests
    SOURCES
        MapCipherTest.cpp
        ModelFileTest.cpp
        SourceModelTest.cpp
    DEPS muimport_formats)

# CA-05 of slice 3: the reading of the body reserves nothing for a count before checking it. It is a test program of
# its own, because the allocation counter replaces the global allocation functions of C++ for the whole program that
# links it (tests/architecture/frame_allocations).
nexum_add_tests(muimport_allocation_tests
    SOURCES
        SourceModelAllocationTest.cpp
    DEPS muimport_formats nexum_test_allocation_counter)
