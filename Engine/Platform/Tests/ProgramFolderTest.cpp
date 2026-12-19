// The folder of the program (the plan of slice 6, "O arquivo de dados"): the folder where the build put the
// test program, whatever the current folder is, so a program finds the files that go with it, such as the
// folder data of MuClient.
#include <doctest/doctest.h>

#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>

#include "Nexum/Platform/ProgramFolder.hpp"
#include "Nexum/TestSupport/OutputFolder.hpp"

using nexum::platform::ProgramFolder;

// The program file of these tests, written in by Tests/CMakeLists.txt when the program is built.
#ifndef NEXUM_TEST_PROGRAM_FILE
#error "NEXUM_TEST_PROGRAM_FILE is missing: Tests/CMakeLists.txt gives it"
#endif

namespace {

// The program file of these tests, as the build wrote it.
[[nodiscard]] std::filesystem::path ProgramFile() {
    // The prefix u8 makes the text UTF-8, whatever the code page of the system.
    return {std::u8string_view{u8"" NEXUM_TEST_PROGRAM_FILE}};
}

// Makes another folder the current one while it exists, and the one before it current again at the end, even
// when the test fails.
class CurrentFolderFor {
public:
    explicit CurrentFolderFor(const std::filesystem::path& folder)
        : m_before(std::filesystem::current_path()) {
        std::filesystem::current_path(folder);
    }
    CurrentFolderFor(const CurrentFolderFor&) = delete;
    CurrentFolderFor& operator=(const CurrentFolderFor&) = delete;
    CurrentFolderFor(CurrentFolderFor&&) = delete;
    CurrentFolderFor& operator=(CurrentFolderFor&&) = delete;

    ~CurrentFolderFor() {
        std::error_code ignored;
        std::filesystem::current_path(m_before, ignored);
    }

private:
    std::filesystem::path m_before;
};

} // namespace

TEST_CASE("the folder of the program is the folder of the program file, whatever the current folder is") {
    const std::filesystem::path program = ProgramFile();
    REQUIRE(std::filesystem::is_regular_file(program));
    // CTest runs the program in its own folder, so the test first makes another folder current: a folder of
    // the program that came from the current folder would be that one.
    const std::filesystem::path elsewhere = nexum::test_support::FreshFolder("program_folder_test");
    REQUIRE_FALSE(std::filesystem::equivalent(elsewhere, program.parent_path()));
    const CurrentFolderFor current(elsewhere);

    const auto folder = ProgramFolder();
    REQUIRE_MESSAGE(folder.has_value(), (folder ? std::string{} : folder.error().message));
    CHECK(folder->is_absolute());
    // Without a separator at the end: the last part of the path is the folder itself.
    CHECK(folder->has_filename());
    CHECK(std::filesystem::equivalent(*folder, program.parent_path()));
    CHECK(std::filesystem::equivalent(*folder / program.filename(), program));
    // Asked again, it is the same folder.
    const auto again = ProgramFolder();
    REQUIRE(again.has_value());
    CHECK(*again == *folder);
}
