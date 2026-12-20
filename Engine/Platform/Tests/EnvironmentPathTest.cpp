// The path that an environment variable names (slice 6, for the test of the real cache of CA-14): a test that
// reads a folder of the computer of the developer, such as the real cache of a game, finds it so. CTest gives
// this program a variable with the folder of the program and one with an empty value (ENVIRONMENT in
// Tests/CMakeLists.txt), so the test runs through CTest. These cases prove the function, not the criterion.
#include <doctest/doctest.h>

#include <filesystem>
#include <optional>
#include <string_view>

#include "Nexum/Platform/EnvironmentPath.hpp"

using nexum::platform::EnvironmentPath;

// The program file of these tests, written in by Tests/CMakeLists.txt when the program is built.
#ifndef NEXUM_TEST_PROGRAM_FILE
#error "NEXUM_TEST_PROGRAM_FILE is missing: Tests/CMakeLists.txt gives it"
#endif

namespace {

// The variable that CTest gives this program, with the folder of the program.
constexpr const char* kFolderVariable = "NEXUM_TEST_ENVIRONMENT_PATH";

// The folder of the program file of these tests, as the build wrote it.
[[nodiscard]] std::filesystem::path ProgramFolderOfTheBuild() {
    // The prefix u8 makes the text UTF-8, whatever the code page of the system.
    return std::filesystem::path(std::u8string_view{u8"" NEXUM_TEST_PROGRAM_FILE}).parent_path();
}

} // namespace

TEST_CASE("the path of an environment variable is its value, in UTF-8 on every system") {
    const std::optional<std::filesystem::path> path = EnvironmentPath(kFolderVariable);
    REQUIRE_MESSAGE(path.has_value(), kFolderVariable,
                    " comes from CTest (Tests/CMakeLists.txt): run the tests through CTest");
    CHECK(*path == ProgramFolderOfTheBuild());
    CHECK(std::filesystem::equivalent(*path, ProgramFolderOfTheBuild()));
    // Asked again, it is the same path.
    CHECK(EnvironmentPath(kFolderVariable) == path);
}

TEST_CASE("a variable that the program does not have, or whose value is empty, names no path") {
    CHECK_FALSE(EnvironmentPath("NEXUM_TEST_ENVIRONMENT_NOT_GIVEN").has_value());
    // An empty path would name the current folder.
    CHECK_FALSE(EnvironmentPath("NEXUM_TEST_ENVIRONMENT_EMPTY").has_value());
}
