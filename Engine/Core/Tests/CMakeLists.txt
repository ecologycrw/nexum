nexum_add_tests(nexum_core_tests
    SOURCES
        AssertTest.cpp
        ByteReaderTest.cpp
        ByteWriterTest.cpp
        Fnv1aTest.cpp
        FrameArenaTest.cpp
        HandlePoolTest.cpp
        ImageTest.cpp
        JsonTest.cpp
        MathTest.cpp
        ResultTest.cpp
        Sha256Test.cpp
        Utf8Test.cpp
        VersionTest.cpp
    DEPS Nexum::Core)

# A false NEXUM_ASSERT ends the development build with the condition, the file and the line, and the player build
# goes on (specs/0000-fundacao/spec.md, CA-04). The program does not run as a test of its own: a script runs it
# and checks how it ended, because CTest cannot accept a program ended by a signal.
nexum_add_program(nexum_core_assert_failure_program
    SOURCES AssertFailureTest.cpp
    DEPS Nexum::Core nexum_test_main doctest::doctest)
add_test(NAME nexum_core_assert_failure_tests
    COMMAND "${CMAKE_COMMAND}"
        -DPROGRAM=$<TARGET_FILE:nexum_core_assert_failure_program>
        -DASSERTS_ENABLED=${NEXUM_AUTHORING}
        -P "${CMAKE_CURRENT_SOURCE_DIR}/CheckAssertFailure.cmake")

# A fuzz target for each reader of outside data: its seeds run here as a test on every system.
nexum_add_fuzz_target(nexum_core_parse_version
    SOURCES ParseVersionFuzzTest.cpp
    SEEDS "${CMAKE_CURRENT_SOURCE_DIR}/FuzzSeeds/ParseVersion"
    DEPS Nexum::Core)
# CA-03 of slice 6: the JSON reader, which reads texts from outside, such as the data files of a game (INV-12).
nexum_add_fuzz_target(nexum_core_json
    SOURCES JsonFuzzTest.cpp
    SEEDS "${CMAKE_CURRENT_SOURCE_DIR}/FuzzSeeds/Json"
    DEPS Nexum::Core)
