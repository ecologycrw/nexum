#pragma once

#include <filesystem>
#include <string_view>
#include <system_error>

// The build folder of the test program, written in by tests/support/CMakeLists.txt when the program is built.
#ifndef NEXUM_TEST_BUILD_FOLDER
#error "NEXUM_TEST_BUILD_FOLDER is missing: link the test program to nexum_test_paths"
#endif

namespace nexum::test_support {

// The build folder of the test program, where CTest runs it. It comes from the build and not from the current
// folder, so a test program run by hand from another folder, such as the root of the repository, still writes
// its files inside the build folder (P-0033).
[[nodiscard]] inline std::filesystem::path BuildFolder() {
    // The prefix u8 makes the text UTF-8, whatever the code page of the system.
    return {std::u8string_view{u8"" NEXUM_TEST_BUILD_FOLDER}};
}

// A folder of its own for the files a test writes, `group` inside the build folder of the test program,
// emptied at the start of each test.
[[nodiscard]] inline std::filesystem::path FreshFolder(const std::filesystem::path& group) {
    const std::filesystem::path folder = BuildFolder() / group;
    std::error_code ignored;
    std::filesystem::remove_all(folder, ignored);
    std::filesystem::create_directories(folder);
    return folder;
}

// The same, `group/name`, for the test programs with a folder for each test.
[[nodiscard]] inline std::filesystem::path FreshFolder(std::string_view group, std::string_view name) {
    return FreshFolder(std::filesystem::path(group) / name);
}

} // namespace nexum::test_support
