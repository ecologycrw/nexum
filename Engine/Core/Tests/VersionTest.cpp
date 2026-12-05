#include <array>
#include <string_view>

#include <doctest/doctest.h>

#include "Nexum/Core/Version.hpp"

using nexum::core::EngineVersion;
using nexum::core::ParseVersion;
using nexum::core::ToString;
using nexum::core::Version;

TEST_CASE("the engine reports the version it was built with") {
    CHECK(EngineVersion() == Version{0, 0, 0});
}

TEST_CASE("a version is read from its three numbers") {
    const auto version = ParseVersion("1.20.300");

    REQUIRE(version.has_value());
    CHECK(*version == Version{1, 20, 300});
}

TEST_CASE("a version is written as its three numbers") {
    CHECK(ToString(Version{1, 20, 300}) == "1.20.300");
}

TEST_CASE("versions are ordered by major, then minor, then patch") {
    CHECK(Version{1, 0, 0} > Version{0, 9, 9});
    CHECK(Version{1, 2, 0} > Version{1, 1, 9});
    CHECK(Version{1, 1, 2} > Version{1, 1, 1});
}

TEST_CASE("invalid version text is refused with a reason") {
    struct Invalid {
        std::string_view text;
        std::string_view reason;
    };
    // The reason names the part that failed and the text left from there on.
    constexpr std::array<Invalid, 12> kInvalidTexts{{
        {.text = "", .reason = "expected a number in the version, found ''"},
        {.text = "1", .reason = "expected a dot in the version, found ''"},
        {.text = "1.2", .reason = "expected a dot in the version, found ''"},
        {.text = "1.2.", .reason = "expected a number in the version, found ''"},
        {.text = ".1.2", .reason = "expected a number in the version, found '.1.2'"},
        {.text = "1..2", .reason = "expected a number in the version, found '.2'"},
        {.text = "a.b.c", .reason = "expected a number in the version, found 'a.b.c'"},
        {.text = "1.2.3.4", .reason = "unexpected text after the version: '.4'"},
        {.text = "1.2.3 ", .reason = "unexpected text after the version: ' '"},
        {.text = " 1.2.3", .reason = "expected a number in the version, found ' 1.2.3'"},
        {.text = "-1.2.3", .reason = "expected a number in the version, found '-1.2.3'"},
        {.text = "1.2.99999999999", .reason = "expected a number in the version, found '99999999999'"},
    }};

    for (const Invalid& invalid : kInvalidTexts) {
        CAPTURE(invalid.text);
        const auto version = ParseVersion(invalid.text);

        REQUIRE_FALSE(version.has_value());
        CHECK(version.error().message == invalid.reason);
    }
}
