// The command line of muimport (CA-11 and CA-12 of slice 3): the command check with its folder, and each
// wrong command line refused with its exact reason, which the program ends with the code 2.
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include <doctest/doctest.h>

#include "MuImport/App/Options.hpp"

namespace {

using muimport::app::Command;
using muimport::app::ParseOptions;

[[nodiscard]] std::string Refusal(const std::vector<std::string_view>& arguments) {
    const auto options = ParseOptions(arguments);
    REQUIRE_FALSE(options.has_value());
    return options.error().message;
}

TEST_CASE("[0003-CA-11] the command check reads the folder of the installation") {
    const std::vector<std::string_view> given{"muimport", "check", "--data", "Game/Data"};
    const auto options = ParseOptions(given);
    REQUIRE(options.has_value());
    CHECK(options->command == Command::Check);
    CHECK(options->data == std::filesystem::path("Game/Data"));
}

TEST_CASE("[0003-CA-12] a wrong command line is refused with the reason") {
    struct Case {
        std::vector<std::string_view> arguments;
        std::string_view reason;
    };
    for (const Case& refused : std::vector<Case>{
             {{"muimport"}, "muimport needs a command"},
             {{}, "muimport needs a command"},
             {{"muimport", "--data", "x"}, "unknown command '--data'"},
             {{"muimport", "Check", "--data", "x"}, "unknown command 'Check'"},
             {{"muimport", "check"}, "--data is missing: check needs the folder of the installation"},
             {{"muimport", "check", "--data"}, "--data needs a value"},
             {{"muimport", "check", "--data", ""}, "--data needs a folder, not an empty text"},
             {{"muimport", "check", "--data", "x", "--data", "y"}, "--data was given twice"},
             {{"muimport", "check", "--cache", "x"}, "unknown option '--cache'"},
             {{"muimport", "check", "--data", "x", "y"}, "unexpected argument 'y'"},
         }) {
        CAPTURE(refused.reason);
        CHECK(Refusal(refused.arguments) == refused.reason);
    }
}

} // namespace
