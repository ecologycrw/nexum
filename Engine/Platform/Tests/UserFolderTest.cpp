// The user folder of a program (CA-04 of slice 5): it exists after it is asked for and takes a file written
// and removed. The folder is a real one of the user, such as %APPDATA% on Windows, so the test uses names of
// its own, apart from those of the programs, and leaves nothing behind.
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

#include "Nexum/Platform/FileBytes.hpp"
#include "Nexum/Platform/UserFolder.hpp"

using nexum::platform::ReadFileBytes;
using nexum::platform::UserFolder;
using nexum::platform::WriteFileBytes;

namespace {

constexpr std::string_view kTestOrganization = "Nexum Tests";
constexpr std::string_view kTestProgram = "Platform Tests";

// Takes away, at the end of the test, the file and the two folders that it made, even when the test fails.
// Only std::filesystem::remove, which never removes a folder that is not empty, and only a folder that ends
// with the names of the test, so a wrong answer of the code under test never removes anything else.
class LeaveNothingBehind {
public:
    explicit LeaveNothingBehind(std::filesystem::path file) : m_file(std::move(file)) {}
    LeaveNothingBehind(const LeaveNothingBehind&) = delete;
    LeaveNothingBehind& operator=(const LeaveNothingBehind&) = delete;
    LeaveNothingBehind(LeaveNothingBehind&&) = delete;
    LeaveNothingBehind& operator=(LeaveNothingBehind&&) = delete;

    ~LeaveNothingBehind() {
        const std::filesystem::path program = m_file.parent_path();
        const std::filesystem::path organization = program.parent_path();
        if (program.filename() != kTestProgram || organization.filename() != kTestOrganization) {
            return;
        }
        std::error_code ignored;
        std::filesystem::remove(m_file, ignored);
        std::filesystem::remove(program, ignored);
        std::filesystem::remove(organization, ignored);
    }

private:
    std::filesystem::path m_file;
};

std::string ReasonOf(std::string_view organization, std::string_view program) {
    const auto folder = UserFolder(organization, program);
    REQUIRE_FALSE(folder.has_value());
    return folder.error().message;
}

} // namespace

TEST_CASE("[0005-CA-04] the user folder exists after it is asked for, and takes a file written and removed") {
    const auto folder = UserFolder(kTestOrganization, kTestProgram);
    REQUIRE_MESSAGE(folder.has_value(), (folder ? std::string{} : folder.error().message));
    const std::filesystem::path file = *folder / "user-folder-test.bin";
    const LeaveNothingBehind cleanup(file);

    CHECK(folder->is_absolute());
    CHECK(folder->filename() == kTestProgram);
    CHECK(folder->parent_path().filename() == kTestOrganization);
    CHECK(std::filesystem::is_directory(*folder));
    // Asked again, it is the same folder.
    const auto again = UserFolder(kTestOrganization, kTestProgram);
    REQUIRE(again.has_value());
    CHECK(*again == *folder);

    const std::array<std::byte, 3> bytes{std::byte{0x4E}, std::byte{0x00}, std::byte{0xFF}};
    const auto written = WriteFileBytes(file, bytes);
    REQUIRE_MESSAGE(written.has_value(), (written ? std::string{} : written.error().message));
    const auto read = ReadFileBytes(file, bytes.size());
    REQUIRE_MESSAGE(read.has_value(), (read ? std::string{} : read.error().message));
    CHECK(std::equal(read->begin(), read->end(), bytes.begin(), bytes.end()));

    std::error_code error;
    CHECK(std::filesystem::remove(file, error));
    CHECK_FALSE(error);
    CHECK_FALSE(std::filesystem::exists(file));
}

TEST_CASE("[0005-CA-04] a name of the user folder outside the rule is refused with the reason") {
    const std::string organizationRule =
        "the name of the organization must be ASCII letters, digits and spaces, "
        "not empty and without a space at either end";
    const std::string programRule = "the name of the program must be ASCII letters, digits and spaces, "
                                    "not empty and without a space at either end";

    CHECK(ReasonOf("", kTestProgram) == organizationRule);
    CHECK(ReasonOf(" Nexum Tests", kTestProgram) == organizationRule);
    CHECK(ReasonOf("Nexum/Tests", kTestProgram) == organizationRule);
    CHECK(ReasonOf(kTestOrganization, "") == programRule);
    CHECK(ReasonOf(kTestOrganization, "..") == programRule);
    CHECK(ReasonOf(kTestOrganization, "Platform\\Tests") == programRule);
    CHECK(ReasonOf(kTestOrganization, "Platform Tests ") == programRule);
    CHECK(ReasonOf(kTestOrganization, "Plataforma A\xC3\xA7\xC3\xA3o") == programRule);
}
