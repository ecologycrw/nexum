// The status of a path (CA-11 of slice 3): the kind, the size and the time of the last change that the
// importer compares to prove that an installation did not change, read without opening the file.
#include <doctest/doctest.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ios>
#include <string>
#include <system_error>

#include "Nexum/Platform/PathStatus.hpp"

using nexum::platform::PathKind;
using nexum::platform::PathStatus;
using nexum::platform::ReadPathStatus;

namespace {

// A folder of its own inside the build folder, where CTest runs the tests, emptied at the start of each test.
std::filesystem::path FreshFolder(const char* name) {
    const std::filesystem::path folder = std::filesystem::current_path() / "path_status_test_output" / name;
    std::error_code ignored;
    std::filesystem::remove_all(folder, ignored);
    std::filesystem::create_directories(folder);
    return folder;
}

// Writes the file with the C++ library, outside the code under test.
void WriteWithTheLibrary(const std::filesystem::path& file, std::size_t size) {
    std::ofstream output(file, std::ios::binary);
    for (std::size_t index = 0; index < size; ++index) {
        output.put('x');
    }
}

PathStatus StatusOf(const std::filesystem::path& path) {
    const auto status = ReadPathStatus(path);
    REQUIRE_MESSAGE(status.has_value(), (status ? std::string{} : status.error().message));
    return *status;
}

} // namespace

TEST_CASE("[0003-CA-11] the status of a file gives its kind and its size, and of a folder its kind") {
    const std::filesystem::path folder = FreshFolder("kinds");
    WriteWithTheLibrary(folder / "five.bin", 5);
    WriteWithTheLibrary(folder / "empty.bin", 0);

    const PathStatus file = StatusOf(folder / "five.bin");
    CHECK(file.kind == PathKind::File);
    CHECK(file.size == 5);
    const PathStatus empty = StatusOf(folder / "empty.bin");
    CHECK(empty.kind == PathKind::File);
    CHECK(empty.size == 0);
    const PathStatus inside = StatusOf(folder);
    CHECK(inside.kind == PathKind::Folder);
    CHECK(inside.size == 0);
}

TEST_CASE("[0003-CA-11] the status of a file follows the time of its last change") {
    const std::filesystem::path file = FreshFolder("times") / "file.bin";
    WriteWithTheLibrary(file, 3);
    // The times are set apart from the clock: one hour before the writing, and 10 seconds after that.
    const std::filesystem::file_time_type written = std::filesystem::last_write_time(file);
    const std::filesystem::file_time_type before = written - std::chrono::hours{1};
    std::filesystem::last_write_time(file, before);
    const PathStatus first = StatusOf(file);
    std::filesystem::last_write_time(file, before + std::chrono::seconds{10});
    const PathStatus second = StatusOf(file);

    CHECK(second.lastChange - first.lastChange == std::int64_t{10'000'000'000});
    CHECK(second.size == first.size);
}

TEST_CASE("[0003-CA-11] a path that does not exist is refused, and the reason does not name it") {
    const std::filesystem::path missing = FreshFolder("missing_folder_name") / "missing_file_name.bin";
    const auto status = ReadPathStatus(missing);
    REQUIRE_FALSE(status.has_value());
    const std::string& reason = status.error().message;
    CHECK(reason.starts_with("the system could not give its status: "));
    CHECK(reason.size() > std::string("the system could not give its status: ").size());
    CHECK(reason.find("missing_folder_name") == std::string::npos);
    CHECK(reason.find("missing_file_name") == std::string::npos);
}
