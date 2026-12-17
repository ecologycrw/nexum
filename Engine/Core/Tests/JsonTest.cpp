// The JSON reader of the engine (specs/0006-classes-e-monstros/plan.md, "O leitor de JSON", and ADR 0050):
// what it reads, and each text it refuses with the exact reason and the line and column, counted by hand in
// each text.
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "Nexum/Core/Json.hpp"

using nexum::core::JsonDocument;
using nexum::core::JsonKind;
using nexum::core::JsonMember;
using nexum::core::JsonValue;
using nexum::core::kJsonMaxBytes;
using nexum::core::ReadJson;

using namespace std::string_view_literals;

namespace {

struct Refused {
    std::string_view text;
    std::string_view reason;
};

[[nodiscard]] JsonDocument Read(std::string_view text) {
    auto document = ReadJson(text);
    INFO("the reason: ", document ? std::string() : document.error().message);
    REQUIRE(document.has_value());
    return std::move(*document);
}

void CheckRefusals(std::initializer_list<Refused> refusals) {
    for (const Refused& refused : refusals) {
        CAPTURE(refused.text);
        const auto document = ReadJson(refused.text);
        REQUIRE_FALSE(document.has_value());
        CHECK(document.error().message == refused.reason);
    }
}

[[nodiscard]] JsonValue MemberOf(const JsonValue& object, std::string_view name) {
    const auto member = object.Member(name);
    INFO("the member: ", name);
    REQUIRE(member.has_value());
    return *member;
}

} // namespace

TEST_CASE("[0006-CA-03] JSON reads objects, lists, numbers, texts, true, false and null") {
    const JsonDocument document = Read(R"({
        "name": "Archer", "speed": 0.28, "action": 2, "loop": true, "stop": false, "none": null,
        "parts": ["head", 38, -0.5], "inner": {"k": -3}, "empty": {}, "nothing": []
    })");
    const JsonValue root = document.Root();
    REQUIRE(root.Kind() == JsonKind::Object);

    // The members come in the order of the text.
    std::vector<std::string_view> names;
    for (const JsonMember member : root.Members()) {
        names.push_back(member.name);
    }
    CHECK(names == std::vector<std::string_view>{"name", "speed", "action", "loop", "stop", "none", "parts",
                                                 "inner", "empty", "nothing"});
    CHECK(root.Members().size() == 10);

    CHECK(MemberOf(root, "name").Kind() == JsonKind::Text);
    CHECK(MemberOf(root, "name").AsText() == "Archer");
    CHECK(MemberOf(root, "speed").Kind() == JsonKind::Number);
    CHECK(MemberOf(root, "speed").AsNumber() == 0.28);
    CHECK(MemberOf(root, "action").AsInteger() == 2);
    CHECK(MemberOf(root, "action").AsNumber() == 2.0);
    CHECK(MemberOf(root, "loop").Kind() == JsonKind::Boolean);
    CHECK(MemberOf(root, "loop").AsBoolean() == true);
    CHECK(MemberOf(root, "stop").AsBoolean() == false);
    CHECK(MemberOf(root, "none").Kind() == JsonKind::Null);
    CHECK(MemberOf(MemberOf(root, "inner"), "k").AsInteger() == -3);
    CHECK(MemberOf(root, "empty").Kind() == JsonKind::Object);
    CHECK(MemberOf(root, "empty").Members().empty());
    CHECK(MemberOf(root, "nothing").Kind() == JsonKind::List);
    CHECK(MemberOf(root, "nothing").Items().empty());
    CHECK_FALSE(root.Member("missing").has_value());
    CHECK_FALSE(root.Member("Name").has_value());

    // The items of a list come in order.
    const JsonValue parts = MemberOf(root, "parts");
    REQUIRE(parts.Items().size() == 3);
    auto item = parts.Items().begin();
    CHECK((*item).AsText() == "head");
    ++item;
    CHECK((*item).AsInteger() == 38);
    CHECK((*item++).AsNumber() == 38.0);
    CHECK((*item).AsNumber() == -0.5);
    CHECK(++item == parts.Items().end());

    // A view of another kind gives nothing.
    CHECK_FALSE(MemberOf(root, "speed").AsText().has_value());
    CHECK_FALSE(MemberOf(root, "name").AsNumber().has_value());
    CHECK_FALSE(MemberOf(root, "name").AsInteger().has_value());
    CHECK_FALSE(MemberOf(root, "none").AsBoolean().has_value());
    CHECK_FALSE(MemberOf(root, "loop").AsInteger().has_value());
    CHECK_FALSE(parts.Member("head").has_value());
    CHECK(parts.Members().empty());
    CHECK(root.Items().empty());
    CHECK(MemberOf(root, "name").Items().empty());
}

TEST_CASE(
    "[0006-CA-03] JSON gives the integer only for a number written as an integer that fits in 64 bits") {
    struct Number {
        std::string_view text;
        std::optional<std::int64_t> integer;
        double number;
    };
    for (const Number& expected : {
             Number{.text = "0", .integer = 0, .number = 0.0},
             Number{.text = "-3", .integer = -3, .number = -3.0},
             Number{.text = "9223372036854775807",
                    .integer = std::numeric_limits<std::int64_t>::max(),
                    .number = 9223372036854775807.0},
             Number{.text = "-9223372036854775808",
                    .integer = std::numeric_limits<std::int64_t>::min(),
                    .number = -9223372036854775808.0},
             // Past the integers of 64 bits with a sign, a number is still a number.
             Number{.text = "9223372036854775808", .integer = std::nullopt, .number = 9223372036854775808.0},
             Number{
                 .text = "18446744073709551616", .integer = std::nullopt, .number = 18446744073709551616.0},
             // A fraction or an exponent makes a number that is not written as an integer.
             Number{.text = "2.0", .integer = std::nullopt, .number = 2.0},
             Number{.text = "1e2", .integer = std::nullopt, .number = 100.0},
             Number{.text = "-0.5", .integer = std::nullopt, .number = -0.5},
             // The edges of a finite double, and a number too small for one, which is 0.
             Number{
                 .text = "1.7976931348623157e308", .integer = std::nullopt, .number = 1.7976931348623157e308},
             Number{.text = "1e-400", .integer = std::nullopt, .number = 0.0},
         }) {
        CAPTURE(expected.text);
        const JsonDocument document = Read(expected.text);
        CHECK(document.Root().Kind() == JsonKind::Number);
        CHECK(document.Root().AsInteger() == expected.integer);
        CHECK(document.Root().AsNumber() == expected.number);
    }
}

TEST_CASE("[0006-CA-03] JSON gives texts and names with their escapes read") {
    const JsonDocument document =
        Read(R"({"\u0061b": ["a\"b\\c\/d\u00e7\ud83d\ude00\n", "nul\u0000end", ""]})");
    CHECK((*document.Root().Members().begin()).name == "ab");
    const JsonValue texts = MemberOf(document.Root(), "ab");
    REQUIRE(texts.Items().size() == 3);
    auto text = texts.Items().begin();
    CHECK((*text++).AsText() == "a\"b\\c/d\xC3\xA7\xF0\x9F\x98\x80\n"sv);
    CHECK((*text++).AsText() == "nul\0end"sv);
    CHECK((*text).AsText() == ""sv);

    // A member may have an empty name, asked for with or without an address.
    const JsonDocument empty = Read(R"({"": 5})");
    CHECK(MemberOf(empty.Root(), "").AsInteger() == 5);
    CHECK(MemberOf(empty.Root(), std::string_view{}).AsInteger() == 5);
}

TEST_CASE("[0006-CA-03] a JSON text can be a single value, with spaces around it") {
    CHECK(Read(" \t\r\n 42 \n").Root().AsInteger() == 42);
    CHECK(Read(R"("alone")").Root().AsText() == "alone");
    CHECK(Read("true").Root().AsBoolean() == true);
    CHECK(Read("null").Root().Kind() == JsonKind::Null);
    CHECK(Read("[]").Root().Items().empty());
}

TEST_CASE("[0006-CA-03] the values of a JSON document stay valid when the document moves") {
    JsonDocument first = Read(R"({"name": "Lantern", "number": 14})");
    const JsonValue name = MemberOf(first.Root(), "name");

    JsonDocument second = std::move(first);
    CHECK(name.AsText() == "Lantern");

    JsonDocument third = Read("[]");
    third = std::move(second);
    CHECK(name.AsText() == "Lantern");
    CHECK(MemberOf(third.Root(), "number").AsInteger() == 14);
}

TEST_CASE("[0006-CA-03] JSON reads a text of up to 1 MiB, nested as deep as it fits") {
    // A list with spaces up to the limit.
    const std::string spaces = "[" + std::string(kJsonMaxBytes - 2, ' ') + "]";
    REQUIRE(spaces.size() == kJsonMaxBytes);
    CHECK(Read(spaces).Root().Items().empty());

    // Lists inside lists, as deep as the limit allows.
    const std::size_t listDepth = kJsonMaxBytes / 2;
    const std::string lists = std::string(listDepth, '[') + std::string(listDepth, ']');
    const JsonDocument listDocument = Read(lists);
    std::size_t listsInside = 0;
    for (JsonValue list = listDocument.Root(); !list.Items().empty(); list = *list.Items().begin()) {
        ++listsInside;
    }
    CHECK(listsInside == listDepth - 1);

    // Objects inside objects, each with the same name as the one around it.
    const std::size_t objectDepth = (kJsonMaxBytes - 1) / 6;
    std::string objects;
    for (std::size_t level = 0; level < objectDepth; ++level) {
        objects += R"({"a":)";
    }
    objects += "1" + std::string(objectDepth, '}');
    const JsonDocument objectDocument = Read(objects);
    JsonValue object = objectDocument.Root();
    for (std::size_t level = 0; level < objectDepth; ++level) {
        object = MemberOf(object, "a");
    }
    CHECK(object.AsInteger() == 1);
}

TEST_CASE("[0006-CA-03] JSON refuses a text over 1 MiB before the library") {
    // Valid JSON, which the library would read.
    const std::string text = "[" + std::string(kJsonMaxBytes - 1, ' ') + "]";
    const auto document = ReadJson(text);
    REQUIRE_FALSE(document.has_value());
    CHECK(document.error().message == "the text has 1048577 bytes, more than the limit of 1048576");
}

TEST_CASE("[0006-CA-03] JSON refuses a text that is not UTF-8, before the library, with the place") {
    CheckRefusals({
        {.text = "[\"a\xFF"
                 "b\"]",
         .reason = "the text is not UTF-8, at line 1, column 4"},
        // The column counts characters: the 2 bytes of the c with cedilla are one.
        {.text = "{\n\"\xC3\xA7\": \"\xE9t\xE9\"}", .reason = "the text is not UTF-8, at line 2, column 7"},
        // A character cut by the end of the text, after the value.
        {.text = "[1]\xC3", .reason = "the text is not UTF-8, at line 1, column 4"},
        // A surrogate of UTF-16 written in UTF-8.
        {.text = "[\"\xED\xA0\x80\"]", .reason = "the text is not UTF-8, at line 1, column 3"},
    });
}

TEST_CASE("[0006-CA-03] JSON refuses a text with the byte 0, before the library, with the place") {
    CheckRefusals({
        {.text = "[1,\0 2]"sv, .reason = "the text has the byte 0, at line 1, column 4"},
        {.text = "{\"a\xC3\xA7\0\": 1}"sv, .reason = "the text has the byte 0, at line 1, column 5"},
        {.text = "[1]\n\0"sv, .reason = "the text has the byte 0, at line 2, column 1"},
    });
}

TEST_CASE("[0006-CA-03] JSON refuses a comment, with the place") {
    CheckRefusals({
        {.text = R"({"a": 1 /* x */})",
         .reason = "the text has a comment, which JSON does not allow, at line 1, column 9"},
        {.text = "// title\n{}",
         .reason = "the text has a comment, which JSON does not allow, at line 1, column 1"},
        {.text = "[1, 2] // end",
         .reason = "the text has a comment, which JSON does not allow, at line 1, column 8"},
        {.text = "{\n  \"a\": 1, /* x */\n  \"b\": 2\n}",
         .reason = "the text has a comment, which JSON does not allow, at line 2, column 11"},
    });
}

TEST_CASE(
    "[0006-CA-03] JSON refuses a comma before the end of a list or an object, with the place of the comma") {
    CheckRefusals({
        {.text = "[1, 2,]",
         .reason = "the text has a comma before the end of a list or an object, at line 1, column 6"},
        {.text = "[1,\n]",
         .reason = "the text has a comma before the end of a list or an object, at line 1, column 3"},
        {.text = "{\r\n  \"a\": 1,\r\n}",
         .reason = "the text has a comma before the end of a list or an object, at line 2, column 9"},
        // The column counts characters: the 2 bytes of each letter with a mark are one.
        {.text = "{\"a\xC3\xA7\xC3\xA3o\": 1,}",
         .reason = "the text has a comma before the end of a list or an object, at line 1, column 11"},
    });
}

TEST_CASE("[0006-CA-03] JSON refuses a number that does not fit in a finite double, with the place") {
    CheckRefusals({
        {.text = "[1e999]", .reason = "the number does not fit in a finite double, at line 1, column 2"},
        {.text = R"({"speed": -1e400})",
         .reason = "the number does not fit in a finite double, at line 1, column 11"},
        {.text = "[\n  1.5e308,\n  2e308\n]",
         .reason = "the number does not fit in a finite double, at line 3, column 3"},
    });
}

TEST_CASE("[0006-CA-03] JSON refuses an object with two members of the same name, at the second") {
    CheckRefusals({
        {.text = R"({"a": 1, "b": 2, "a": 3})",
         .reason = R"(the member "a" is repeated in its object, at line 1, column 18)"},
        // The names are compared after their escapes are read.
        {.text = R"({"a": 1, "\u0061": 2})",
         .reason = R"(the member "a" is repeated in its object, at line 1, column 10)"},
        // An escape in a name before does not move the place.
        {.text = R"({"\u0062": 1, "c": 2, "c": 3})",
         .reason = R"(the member "c" is repeated in its object, at line 1, column 23)"},
        // Of two repeated names, the one first in the text.
        {.text = R"({"x": {"k": 1, "k": 2}, "x": 3})",
         .reason = R"(the member "k" is repeated in its object, at line 1, column 16)"},
        {.text = "{\n  \"speed\": 1,\n  \"speed\": 2\n}",
         .reason = R"(the member "speed" is repeated in its object, at line 3, column 3)"},
    });
    // The same name in two objects, or in another case, is not repeated.
    CHECK(Read(R"([{"a": 1}, {"a": 2}])").Root().Items().size() == 2);
    CHECK(Read(R"({"a": 1, "A": 2})").Root().Members().size() == 2);
}

TEST_CASE("[0006-CA-03] JSON refuses any other text that is not JSON, with the reason and the place") {
    CheckRefusals({
        {.text = "", .reason = "the text has no value, at line 1, column 1"},
        {.text = " \n\t", .reason = "the text has no value, at line 1, column 1"},
        {.text = "\xEF\xBB\xBF{}",
         .reason = "the text starts with a byte order mark, which JSON does not allow, at line 1, column 1"},
        {.text = R"({"a" 1})", .reason = "the text has an unexpected character, at line 1, column 6"},
        {.text = "[1 2]", .reason = "the text has an unexpected character, at line 1, column 4"},
        {.text = "{'a': 1}", .reason = "the text has an unexpected character, at line 1, column 2"},
        {.text = "{a: 1}", .reason = "the text has an unexpected character, at line 1, column 2"},
        {.text = "[NaN]", .reason = "the text has an unexpected character, at line 1, column 2"},
        {.text = "[Infinity]", .reason = "the text has an unexpected character, at line 1, column 2"},
        {.text = "[1, 2", .reason = "the text ends in the middle of the value, at line 1, column 6"},
        {.text = R"({"a": )", .reason = "the text ends in the middle of the value, at line 1, column 7"},
        {.text = "{} []", .reason = "the text goes on after the value, at line 1, column 4"},
        {.text = "[tru]",
         .reason = "the text has a word other than true, false and null, at line 1, column 2"},
        {.text = "[01]", .reason = "the text has an invalid number, at line 1, column 2"},
        {.text = R"(["a\qb"])", .reason = "the text has an invalid string, at line 1, column 4"},
        {.text = "[\"tab\there\"]", .reason = "the text has an invalid string, at line 1, column 6"},
    });
}
