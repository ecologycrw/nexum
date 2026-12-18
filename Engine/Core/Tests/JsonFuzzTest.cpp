// Fuzz target of the JSON reader (cmake/NexumFuzzing.cmake, CA-03 of slice 6): any bytes give a document or a
// refusal, never a crash. A refusal has a reason, and the line and column it names, when it names them, are
// inside the text. Each value of a document gives back only the view of its kind: a number is finite and an
// integer is the same number, a text is UTF-8, and an object has no two members with the same name and finds
// each one by its name. And a document written again, in a single form of this target, is read back as the
// same document. A text may nest lists 524,288 levels deep within 1 MiB, so the walk over the values keeps a
// stack of its own and never calls itself.
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include "Nexum/Core/Json.hpp"
#include "Nexum/Core/Utf8.hpp"

namespace {

using nexum::core::FindNotUtf8;
using nexum::core::JsonItems;
using nexum::core::JsonKind;
using nexum::core::JsonMember;
using nexum::core::JsonMembers;
using nexum::core::JsonValue;

// The place a refusal names, at the end of its reason: ", at line <line>, column <column>".
constexpr std::string_view kAtLine = ", at line ";
constexpr std::string_view kColumn = ", column ";
// The objects whose members are each looked up by the name: the lookup walks the members, so a larger object
// would make a single text of 1 MiB take minutes.
constexpr std::size_t kMembersLookedUp = 64;

// A promise of the reader that does not hold ends the run, which libFuzzer and the test of the seeds take as
// a crash.
void Require(bool promise) {
    if (!promise) {
        std::abort();
    }
}

[[nodiscard]] std::size_t ReadCount(std::string_view digits) {
    std::size_t count = 0;
    const char* const end = digits.data() + digits.size();
    const auto read = std::from_chars(digits.data(), end, count);
    Require(read.ec == std::errc{} && read.ptr == end);
    return count;
}

// The characters of a line, counted by the bytes that start one: in a line that is not all UTF-8, the place
// of the first wrong byte is never past them.
[[nodiscard]] std::size_t CountCharacters(std::string_view line) {
    return static_cast<std::size_t>(std::ranges::count_if(
        line, [](char letter) { return (static_cast<unsigned char>(letter) & 0xC0U) != 0x80U; }));
}

// A refusal says why, and the line and the column it names, both counted from 1, are inside the text: the
// line is one of its lines, and the column is at most one past the last character of that line.
void CheckRefusal(std::string_view text, std::string_view reason) {
    Require(!reason.empty());
    // The reason may quote a name of the text, so the place is the last one.
    const std::size_t atLine = reason.rfind(kAtLine);
    if (atLine == std::string_view::npos) {
        return;
    }
    const std::string_view place = reason.substr(atLine + kAtLine.size());
    const std::size_t atColumn = place.find(kColumn);
    Require(atColumn != std::string_view::npos);
    const std::size_t line = ReadCount(place.substr(0, atColumn));
    const std::size_t column = ReadCount(place.substr(atColumn + kColumn.size()));
    Require(line >= 1 && column >= 1);
    std::size_t lineStart = 0;
    for (std::size_t before = 1; before < line; ++before) {
        const std::size_t lineBreak = text.find('\n', lineStart);
        Require(lineBreak != std::string_view::npos);
        lineStart = lineBreak + 1;
    }
    const std::size_t lineEnd = std::min(text.find('\n', lineStart), text.size());
    Require(column <= CountCharacters(text.substr(lineStart, lineEnd - lineStart)) + 1);
}

// Each value gives back only the view of its kind. A number is finite, and an integer is the same number; a
// text is UTF-8.
void CheckViews(const JsonValue& value) {
    const JsonKind kind = value.Kind();
    Require(value.AsBoolean().has_value() == (kind == JsonKind::Boolean));
    Require(value.AsNumber().has_value() == (kind == JsonKind::Number));
    Require(value.AsText().has_value() == (kind == JsonKind::Text));
    Require(kind == JsonKind::List || value.Items().empty());
    Require(kind == JsonKind::Object || (value.Members().empty() && !value.Member("").has_value()));
    const auto integer = value.AsInteger();
    if (const auto number = value.AsNumber()) {
        Require(std::isfinite(*number));
        Require(!integer || static_cast<double>(*integer) == *number);
    } else {
        Require(!integer.has_value());
    }
    if (const auto text = value.AsText()) {
        Require(!FindNotUtf8(*text).has_value());
    }
}

// A number in the single form: an integer with its digits; any other number in the shortest form that reads
// back as the same double, with a point when that form has neither a point nor an exponent, so it is read
// back as a number that is not an integer.
void WriteNumber(std::string& form, const JsonValue& number) {
    std::array<char, 32> digits{};
    char* const end = digits.data() + digits.size();
    const auto integer = number.AsInteger();
    const auto written = integer ? std::to_chars(digits.data(), end, *integer)
                                 : std::to_chars(digits.data(), end, *number.AsNumber());
    Require(written.ec == std::errc{});
    const std::string_view shortest(digits.data(), written.ptr);
    form += shortest;
    if (!integer && shortest.find_first_of(".e") == std::string_view::npos) {
        form += ".0";
    }
}

// A text in the single form: only the escapes JSON asks for, the quote, the backslash and the control
// characters, and every other character as its own bytes of UTF-8.
void WriteText(std::string& form, std::string_view text) {
    constexpr std::string_view kHexDigits = "0123456789abcdef";
    constexpr unsigned char kFirstNotControl = 0x20U;
    form += '"';
    for (const char letter : text) {
        const auto byte = static_cast<unsigned char>(letter);
        if (letter == '"' || letter == '\\') {
            form += '\\';
            form += letter;
        } else if (byte < kFirstNotControl) {
            form += "\\u00";
            form += kHexDigits[static_cast<std::size_t>(byte) >> 4U];
            form += kHexDigits[static_cast<std::size_t>(byte) & 0x0FU];
        } else {
            form += letter;
        }
    }
    form += '"';
}

// Walks every value of a document once, with a stack of its own, checks the views of each one and writes the
// document in the single form: no spaces, and the members of each object in the order of the text.
class FormWriter {
public:
    [[nodiscard]] std::string Write(const JsonValue& root) {
        m_form.clear();
        m_open.clear();
        Begin(root);
        while (!m_open.empty()) {
            Next();
        }
        return m_form;
    }

private:
    // A list or an object whose values are being written: the values left, and whether one was written.
    struct Open {
        JsonItems::Iterator item;
        JsonItems::Iterator itemsEnd;
        JsonMembers::Iterator member;
        JsonMembers::Iterator membersEnd;
        JsonKind kind = JsonKind::List;
        bool written = false;
    };

    // Writes a value that has no values inside, or opens a list or an object.
    void Begin(const JsonValue& value) {
        CheckViews(value);
        switch (value.Kind()) {
        case JsonKind::Null:
            m_form += "null";
            return;
        case JsonKind::Boolean:
            m_form += *value.AsBoolean() ? "true" : "false";
            return;
        case JsonKind::Number:
            WriteNumber(m_form, value);
            return;
        case JsonKind::Text:
            WriteText(m_form, *value.AsText());
            return;
        case JsonKind::List: {
            m_form += '[';
            const JsonItems items = value.Items();
            m_open.push_back(Open{.item = items.begin(),
                                  .itemsEnd = items.end(),
                                  .member = {},
                                  .membersEnd = {},
                                  .kind = JsonKind::List,
                                  .written = false});
            return;
        }
        case JsonKind::Object: {
            CheckNames(value);
            m_form += '{';
            const JsonMembers members = value.Members();
            m_open.push_back(Open{.item = {},
                                  .itemsEnd = {},
                                  .member = members.begin(),
                                  .membersEnd = members.end(),
                                  .kind = JsonKind::Object,
                                  .written = false});
            return;
        }
        }
    }

    // Writes the next value of the innermost list or object, or closes it. Begin may grow the stack, so the
    // open container is not used after it.
    void Next() {
        Open& open = m_open.back();
        const bool done =
            open.kind == JsonKind::List ? open.item == open.itemsEnd : open.member == open.membersEnd;
        if (done) {
            m_form += open.kind == JsonKind::List ? ']' : '}';
            m_open.pop_back();
            return;
        }
        if (open.written) {
            m_form += ',';
        }
        open.written = true;
        if (open.kind == JsonKind::List) {
            const JsonValue item = *open.item;
            ++open.item;
            Begin(item);
            return;
        }
        const JsonMember member = *open.member;
        ++open.member;
        WriteText(m_form, member.name);
        m_form += ':';
        Begin(member.value);
    }

    // An object has no two members with the same name, each name is UTF-8, and, in a small object, each
    // member is found by its name.
    void CheckNames(const JsonValue& object) {
        const JsonMembers members = object.Members();
        m_names.clear();
        for (const JsonMember member : members) {
            Require(!FindNotUtf8(member.name).has_value());
            m_names.push_back(member.name);
            if (members.size() <= kMembersLookedUp) {
                const auto found = object.Member(member.name);
                Require(found.has_value() && found->Kind() == member.value.Kind());
            }
        }
        std::ranges::sort(m_names);
        Require(std::ranges::adjacent_find(m_names) == m_names.end());
    }

    std::string m_form;
    std::vector<Open> m_open;
    std::vector<std::string_view> m_names;
};

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const std::span<const std::uint8_t> bytes(data, size);
    std::string text(bytes.size(), '\0');
    std::ranges::transform(bytes, text.begin(), [](std::uint8_t byte) { return static_cast<char>(byte); });

    const auto document = nexum::core::ReadJson(text);
    if (!document) {
        CheckRefusal(text, document.error().message);
        return 0;
    }
    FormWriter writer;
    const std::string form = writer.Write(document->Root());
    // The single form of a number may be longer than the one of the text, and a form over the limit is
    // refused before the library, as the tests of the reader show.
    if (form.size() > nexum::core::kJsonMaxBytes) {
        return 0;
    }
    const auto again = nexum::core::ReadJson(form);
    Require(again.has_value());
    Require(writer.Write(again->Root()) == form);
    return 0;
}
