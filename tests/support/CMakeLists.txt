# Failures written as text, never as a dialog, by both main functions below (Nexum/TestSupport/FailuresAsText.hpp).
add_library(nexum_test_failures INTERFACE)
target_include_directories(nexum_test_failures INTERFACE Public)

# The main function shared by every test program (cmake/NexumModule.cmake).
add_library(nexum_test_main OBJECT DoctestMain.cpp)
target_link_libraries(nexum_test_main PUBLIC doctest::doctest PRIVATE nexum_test_failures)
# With the real standard headers, doctest can print std::string_view and other standard types when a check fails.
target_compile_definitions(nexum_test_main PUBLIC DOCTEST_CONFIG_USE_STD_HEADERS)
nexum_apply_defaults(nexum_test_main)

nexum_add_tests(nexum_test_main_tests
    SOURCES DoctestMainTest.cpp)

# A log output in memory, for the tests that check what reaches the log (Nexum/TestSupport/MemoryLogSink.hpp).
# It came from the third copy of the same class in the tests (docs/CONVENTIONS.md, "Regra de três").
add_library(nexum_test_log INTERFACE)
target_include_directories(nexum_test_log INTERFACE Public)
target_link_libraries(nexum_test_log INTERFACE Nexum::Debug)

# A path in UTF-8, for the tests that check the exact text of a refusal that names a file
# (Nexum/TestSupport/Utf8Path.hpp). It came from the fourth copy of the same function in the tests (docs/CONVENTIONS.md,
# "Regra de três").
add_library(nexum_test_paths INTERFACE)
target_include_directories(nexum_test_paths INTERFACE Public)

# The main function of a fuzz target built as a normal test: it runs the target once on each of its seeds
# (cmake/NexumFuzzing.cmake).
add_library(nexum_fuzz_seed_main OBJECT FuzzSeedMain.cpp)
target_link_libraries(nexum_fuzz_seed_main PRIVATE nexum_test_failures)
nexum_apply_defaults(nexum_fuzz_seed_main)

# A seed that fails ends its test at once, with the failure as text and no dialog (specs/0003-importador/spec.md,
# CA-02; P-0021). The program runs from a script, because CTest cannot accept a program ended by a signal, and it is
# not a fuzz target of nexum_add_fuzz_target, so the fuzzing of the CI never runs it. The limit of the script is
# 30 seconds; the one of CTest only keeps the script itself from hanging.
nexum_add_program(nexum_failing_seed_program
    SOURCES FailingSeedTarget.cpp
    DEPS nexum_fuzz_seed_main)
add_test(NAME nexum_failing_seed_ends_its_test_at_once
    COMMAND "${CMAKE_COMMAND}"
        -DPROGRAM=$<TARGET_FILE:nexum_failing_seed_program>
        "-DSEEDS=${CMAKE_CURRENT_SOURCE_DIR}/FuzzSeeds/FailingSeed"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/CheckFailingSeed.cmake")
set_tests_properties(nexum_failing_seed_ends_its_test_at_once PROPERTIES TIMEOUT 60)
