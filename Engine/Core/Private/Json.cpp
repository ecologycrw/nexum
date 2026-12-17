#include "Nexum/Core/Json.hpp"

#include <algorithm>
#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// The library stays in this folder and in the CMakeLists.txt of the module (ADR 0050, INV-10).
#include <yyjson.h>

#include "Nexum/Core/Assert.hpp"
#include "Nexum/Core/Utf8.hpp"

namespace nexum::core {

// What a document holds: the text and the values the library read from it.
struct JsonDocument::State {
    struct FreeDocument {
        void operator()(yyjson_doc* read) const noexcept { yyjson_doc_free(read); }
    };

    // A copy of the text, with the zeros the library reads past its end. The library reads it in place
    // (YYJSON_READ_INSITU) and keeps the texts of the values in it, so the copy lives as long as the values,
    // and the place of each name in the text is where its bytes are in the copy.
    std::vector<char> text;
    std::unique_ptr<yyjson_doc, FreeDocument> document;
};

// The only bridge between the values of the library and the views of this module, which the public header
// declares without the library (INV-10).
struct JsonAccess {
    [[nodiscard]] static const yyjson_val* Library(const void* value) noexcept {
        return static_cast<const yyjson_val*>(value);
    }

    [[nodiscard]] static const yyjson_val* Library(const JsonValue& value) noexcept {
        return Library(value.m_value);
    }

    [[nodiscard]] static JsonValue View(const yyjson_val* value) noexcept { return JsonValue(value); }

    [[nodiscard]] static JsonItems Items(const yyjson_val* first, std::size_t size) noexcept {
        JsonItems items;
        items.m_first = first;
        items.m_size = size;
        return items;
    }

    [[nodiscard]] static JsonItems::Iterator ItemsFrom(const JsonItems& items) noexcept {
        JsonItems::Iterator iterator;
        iterator.m_at = items.m_first;
        iterator.m_left = items.m_size;
        return iterator;
    }

    [[nodiscard]] static JsonMembers Members(const yyjson_val* firstName, std::size_t size) noexcept {
        JsonMembers members;
        members.m_firstName = firstName;
        members.m_size = size;
        return members;
    }

    [[nodiscard]] static JsonMembers::Iterator MembersFrom(const JsonMembers& members) noexcept {
        JsonMembers::Iterator iterator;
        iterator.m_name = members.m_firstName;
        iterator.m_left = members.m_size;
        return iterator;
    }

    [[nodiscard]] static Result<JsonDocument> Read(std::string_view text);
};

namespace {

// RFC 8259, section 2: the spaces between the parts of a JSON text.
constexpr std::string_view kJsonSpaces = " \t\n\r";
// What may follow a number in a JSON text: a space, or the end of a list, of an object or of a member.
constexpr std::string_view kAfterNumber = " \t\n\r,]}";
constexpr std::string_view kDigits = "0123456789";
// The byte order mark, U+FEFF in UTF-8, which RFC 8259 (section 8.1) does not let a JSON text start with.
constexpr std::string_view kByteOrderMark = "\xEF\xBB\xBF";

// The line and the column of a byte of a text, both counted from 1.
struct TextPlace {
    std::size_t line = 1;
    // In characters of UTF-8: the bytes of a character count as one.
    std::size_t column = 1;
};

// The place of the byte `at` of `text`, whose bytes before `at` are UTF-8.
[[nodiscard]] TextPlace PlaceOf(std::string_view text, std::size_t at) noexcept {
    const std::string_view before = text.substr(0, at);
    const std::size_t lineBreak = before.rfind('\n');
    TextPlace place;
    place.line += static_cast<std::size_t>(std::ranges::count(before, '\n'));
    for (std::size_t next = lineBreak == std::string_view::npos ? 0 : lineBreak + 1; next < before.size();
         ++place.column) {
        // A byte that starts no character still moves on, so the count always ends.
        next += std::max<std::size_t>(Utf8CharacterAt(before, next).length, 1);
    }
    return place;
}

[[nodiscard]] tl::unexpected<Error> RefusedAt(std::string_view reason, std::string_view text,
                                              std::size_t at) {
    const TextPlace place = PlaceOf(text, at);
    return MakeError(std::string(reason) + ", at line " + std::to_string(place.line) + ", column " +
                     std::to_string(place.column));
}

// The check before the library (P-0046): the library reads the text only within these limits.
[[nodiscard]] Result<void> CheckText(std::string_view text) {
    if (text.size() > kJsonMaxBytes) {
        return MakeError("the text has " + std::to_string(text.size()) + " bytes, more than the limit of " +
                         std::to_string(kJsonMaxBytes));
    }
    if (const auto fault = FindNotUtf8(text)) {
        return RefusedAt("the text is not UTF-8", text, *fault);
    }
    if (const std::size_t zero = text.find('\0'); zero != std::string_view::npos) {
        return RefusedAt("the text has the byte 0", text, zero);
    }
    return {};
}

// The digits at the start of `text`.
[[nodiscard]] std::size_t CountDigits(std::string_view text) noexcept {
    return std::min(text.find_first_not_of(kDigits), text.size());
}

// Whether `text` starts with a whole number of RFC 8259 (section 6): an optional minus, an integer part
// without a leading zero, an optional fraction and an optional exponent, followed by what may follow a
// number.
[[nodiscard]] bool StartsWithWholeNumber(std::string_view text) noexcept {
    if (text.starts_with('-')) {
        text.remove_prefix(1);
    }
    const std::size_t integer = CountDigits(text);
    if (integer == 0 || (integer > 1 && text.starts_with('0'))) {
        return false;
    }
    text.remove_prefix(integer);
    if (text.starts_with('.')) {
        const std::size_t fraction = CountDigits(text.substr(1));
        if (fraction == 0) {
            return false;
        }
        text.remove_prefix(1 + fraction);
    }
    if (text.starts_with('e') || text.starts_with('E')) {
        text.remove_prefix(1);
        if (text.starts_with('+') || text.starts_with('-')) {
            text.remove_prefix(1);
        }
        const std::size_t exponent = CountDigits(text);
        if (exponent == 0) {
            return false;
        }
        text.remove_prefix(exponent);
    }
    return text.empty() || kAfterNumber.find(text.front()) != std::string_view::npos;
}

// Whether `text` starts with a comma that only spaces separate from the end of a list or an object.
[[nodiscard]] bool StartsWithCommaBeforeEnd(std::string_view text) noexcept {
    if (!text.starts_with(',')) {
        return false;
    }
    const std::size_t next = text.find_first_not_of(kJsonSpaces, 1);
    return next != std::string_view::npos && (text[next] == ']' || text[next] == '}');
}

// The reason for each kind of error of the library, in the words of the Nexum.
struct KindReason {
    yyjson_read_code code;
    std::string_view reason;
};

constexpr std::array kKindReasons{
    // The library takes a text without bytes as no text at all.
    KindReason{.code = YYJSON_READ_ERROR_INVALID_PARAMETER, .reason = "the text has no value"},
    KindReason{.code = YYJSON_READ_ERROR_EMPTY_CONTENT, .reason = "the text has no value"},
    KindReason{.code = YYJSON_READ_ERROR_UNEXPECTED_END,
               .reason = "the text ends in the middle of the value"},
    KindReason{.code = YYJSON_READ_ERROR_UNEXPECTED_CONTENT, .reason = "the text goes on after the value"},
    KindReason{.code = YYJSON_READ_ERROR_UNEXPECTED_CHARACTER,
               .reason = "the text has an unexpected character"},
    KindReason{.code = YYJSON_READ_ERROR_INVALID_NUMBER, .reason = "the text has an invalid number"},
    KindReason{.code = YYJSON_READ_ERROR_INVALID_STRING, .reason = "the text has an invalid string"},
    KindReason{.code = YYJSON_READ_ERROR_LITERAL,
               .reason = "the text has a word other than true, false and null"},
};

// Why the library refused a text, where `rest` is the text from the byte where it stopped. A few causes have
// a reason of their own, found in the text itself; the others take the reason of their kind of error.
[[nodiscard]] std::string_view ReasonOf(std::string_view rest, const yyjson_read_err& error) noexcept {
    if (rest.starts_with("//") || rest.starts_with("/*")) {
        return "the text has a comment, which JSON does not allow";
    }
    if (error.pos == 0 && rest.starts_with(kByteOrderMark)) {
        return "the text starts with a byte order mark, which JSON does not allow";
    }
    if (StartsWithCommaBeforeEnd(rest)) {
        return "the text has a comma before the end of a list or an object";
    }
    // The library refuses a number of the right form only when it does not fit in a finite double.
    if (error.code == YYJSON_READ_ERROR_INVALID_NUMBER && StartsWithWholeNumber(rest)) {
        return "the number does not fit in a finite double";
    }
    const auto kind = std::ranges::find(kKindReasons, error.code, &KindReason::code);
    return kind == kKindReasons.end() ? "the text is not JSON" : kind->reason;
}

[[nodiscard]] tl::unexpected<Error> LibraryRefusal(std::string_view text, const yyjson_read_err& error) {
    if (error.code == YYJSON_READ_ERROR_MEMORY_ALLOCATION) {
        return MakeError("there is not enough memory to read the text");
    }
    const std::size_t at = std::min(error.pos, text.size());
    return RefusedAt(ReasonOf(text.substr(at), error), text, at);
}

[[nodiscard]] std::string_view TextOf(const yyjson_val* text) noexcept {
    return {yyjson_get_str(text), yyjson_get_len(text)};
}

// A name of an object, with the byte of its opening quote in the text.
struct PlacedName {
    std::string_view name;
    std::size_t at = 0;

    friend auto operator<=>(const PlacedName&, const PlacedName&) = default;
};

// A member whose name an earlier member of its object has: the name and the byte of its opening quote.
using RepeatedMember = PlacedName;

[[nodiscard]] std::optional<RepeatedMember> FirstInText(const std::optional<RepeatedMember>& one,
                                                        const std::optional<RepeatedMember>& other) {
    if (!one || (other && other->at < one->at)) {
        return other;
    }
    return one;
}

// Walks every object of a document once, without recursion, so a text nested as deep as 1 MiB allows walks
// as well as a flat one, and finds the repeated member that comes first in the text.
class RepeatedMemberSearch {
public:
    explicit RepeatedMemberSearch(const char* textCopy) noexcept : m_textCopy(textCopy) {}

    [[nodiscard]] std::optional<RepeatedMember> Find(const yyjson_val* root) {
        m_containers.assign(1, root);
        std::optional<RepeatedMember> first;
        while (!m_containers.empty()) {
            const yyjson_val* const container = m_containers.back();
            m_containers.pop_back();
            if (yyjson_is_obj(container)) {
                first = FirstInText(first, VisitObject(container));
            } else if (yyjson_is_arr(container)) {
                VisitList(container);
            }
        }
        return first;
    }

private:
    void KeepIfContainer(const yyjson_val* value) {
        if (yyjson_is_obj(value) || yyjson_is_arr(value)) {
            m_containers.push_back(value);
        }
    }

    void VisitList(const yyjson_val* list) {
        yyjson_arr_iter items = yyjson_arr_iter_with(list);
        while (yyjson_val* const item = yyjson_arr_iter_next(&items)) {
            KeepIfContainer(item);
        }
    }

    // The repeated member of one object that comes first in the text: with the names in order, a repeated
    // name is next to the one before it, and the second of the two is the repeated one.
    [[nodiscard]] std::optional<RepeatedMember> VisitObject(const yyjson_val* object) {
        m_names.clear();
        yyjson_obj_iter members = yyjson_obj_iter_with(object);
        while (yyjson_val* const name = yyjson_obj_iter_next(&members)) {
            m_names.push_back(PlacedName{.name = TextOf(name), .at = QuoteOf(name)});
            KeepIfContainer(yyjson_obj_iter_get_val(name));
        }
        std::ranges::sort(m_names);
        std::optional<RepeatedMember> first;
        for (std::size_t next = 1; next < m_names.size(); ++next) {
            if (m_names[next].name == m_names[next - 1].name) {
                first = FirstInText(first, m_names[next]);
            }
        }
        return first;
    }

    // The byte of the opening quote of a name: read in place, its text starts right after the quote.
    [[nodiscard]] std::size_t QuoteOf(const yyjson_val* name) const noexcept {
        const char* const start = yyjson_get_str(name);
        NEXUM_ASSERT(start > m_textCopy);
        return static_cast<std::size_t>(start - m_textCopy) - 1;
    }

    const char* m_textCopy;
    std::vector<const yyjson_val*> m_containers;
    std::vector<PlacedName> m_names;
};

} // namespace

Result<JsonDocument> JsonAccess::Read(std::string_view text) {
    auto state = std::make_unique<JsonDocument::State>();
    state->text.assign(text.size() + YYJSON_PADDING_SIZE, '\0');
    std::ranges::copy(text, state->text.begin());
    yyjson_read_err error{};
    // No option but the reading in place: the library reads strict JSON by default (RFC 8259), and the
    // package has no other mode (ADR 0050).
    state->document.reset(
        yyjson_read_opts(state->text.data(), text.size(), YYJSON_READ_INSITU, nullptr, &error));
    if (!state->document) {
        return LibraryRefusal(text, error);
    }
    RepeatedMemberSearch search(state->text.data());
    if (const auto repeated = search.Find(yyjson_doc_get_root(state->document.get()))) {
        return RefusedAt("the member \"" + std::string(repeated->name) + "\" is repeated in its object", text,
                         repeated->at);
    }
    return JsonDocument(std::move(state));
}

JsonKind JsonValue::Kind() const noexcept {
    const yyjson_val* const value = JsonAccess::Library(*this);
    if (yyjson_is_null(value)) {
        return JsonKind::Null;
    }
    if (yyjson_is_bool(value)) {
        return JsonKind::Boolean;
    }
    if (yyjson_is_num(value)) {
        return JsonKind::Number;
    }
    if (yyjson_is_str(value)) {
        return JsonKind::Text;
    }
    if (yyjson_is_arr(value)) {
        return JsonKind::List;
    }
    // The strict reading gives no other kind: no raw numbers and no value without a kind.
    NEXUM_ASSERT(yyjson_is_obj(value));
    return JsonKind::Object;
}

std::optional<bool> JsonValue::AsBoolean() const noexcept {
    const yyjson_val* const value = JsonAccess::Library(*this);
    if (!yyjson_is_bool(value)) {
        return std::nullopt;
    }
    return yyjson_get_bool(value);
}

std::optional<double> JsonValue::AsNumber() const noexcept {
    const yyjson_val* const value = JsonAccess::Library(*this);
    if (!yyjson_is_num(value)) {
        return std::nullopt;
    }
    return yyjson_get_num(value);
}

std::optional<std::int64_t> JsonValue::AsInteger() const noexcept {
    // The library keeps a number written as an integer as an integer of 64 bits: with a sign when it is
    // negative, without one otherwise.
    const yyjson_val* const value = JsonAccess::Library(*this);
    if (yyjson_is_sint(value)) {
        return yyjson_get_sint(value);
    }
    constexpr auto kLargest = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
    if (yyjson_is_uint(value) && yyjson_get_uint(value) <= kLargest) {
        return static_cast<std::int64_t>(yyjson_get_uint(value));
    }
    return std::nullopt;
}

std::optional<std::string_view> JsonValue::AsText() const noexcept {
    const yyjson_val* const value = JsonAccess::Library(*this);
    if (!yyjson_is_str(value)) {
        return std::nullopt;
    }
    return TextOf(value);
}

std::optional<JsonValue> JsonValue::Member(std::string_view name) const noexcept {
    // An empty name may have no address, which the library takes as no name at all.
    const char* const bytes = name.empty() ? "" : name.data();
    const yyjson_val* const member = yyjson_obj_getn(JsonAccess::Library(*this), bytes, name.size());
    if (member == nullptr) {
        return std::nullopt;
    }
    return JsonAccess::View(member);
}

JsonMembers JsonValue::Members() const noexcept {
    const yyjson_val* const value = JsonAccess::Library(*this);
    if (!yyjson_is_obj(value) || yyjson_obj_size(value) == 0) {
        return {};
    }
    return JsonAccess::Members(unsafe_yyjson_get_first(value), yyjson_obj_size(value));
}

JsonItems JsonValue::Items() const noexcept {
    const yyjson_val* const value = JsonAccess::Library(*this);
    if (!yyjson_is_arr(value)) {
        return {};
    }
    return JsonAccess::Items(yyjson_arr_get_first(value), yyjson_arr_size(value));
}

JsonValue JsonItems::Iterator::operator*() const noexcept {
    NEXUM_ASSERT(m_left > 0);
    return JsonAccess::View(JsonAccess::Library(m_at));
}

JsonItems::Iterator& JsonItems::Iterator::operator++() noexcept {
    NEXUM_ASSERT(m_left > 0);
    --m_left;
    m_at = m_left == 0 ? nullptr : unsafe_yyjson_get_next(JsonAccess::Library(m_at));
    return *this;
}

JsonItems::Iterator JsonItems::Iterator::operator++(int) noexcept {
    const Iterator before = *this;
    ++*this;
    return before;
}

JsonItems::Iterator JsonItems::begin() const noexcept {
    return JsonAccess::ItemsFrom(*this);
}

JsonItems::Iterator JsonItems::end() const noexcept {
    return {};
}

// In the library, the value of a member comes right after its name.
JsonMember JsonMembers::Iterator::operator*() const noexcept {
    NEXUM_ASSERT(m_left > 0);
    const yyjson_val* const name = JsonAccess::Library(m_name);
    return JsonMember{.name = TextOf(name), .value = JsonAccess::View(unsafe_yyjson_get_next(name))};
}

JsonMembers::Iterator& JsonMembers::Iterator::operator++() noexcept {
    NEXUM_ASSERT(m_left > 0);
    --m_left;
    const yyjson_val* const value = unsafe_yyjson_get_next(JsonAccess::Library(m_name));
    m_name = m_left == 0 ? nullptr : unsafe_yyjson_get_next(value);
    return *this;
}

JsonMembers::Iterator JsonMembers::Iterator::operator++(int) noexcept {
    const Iterator before = *this;
    ++*this;
    return before;
}

JsonMembers::Iterator JsonMembers::begin() const noexcept {
    return JsonAccess::MembersFrom(*this);
}

JsonMembers::Iterator JsonMembers::end() const noexcept {
    return {};
}

JsonDocument::JsonDocument(std::unique_ptr<State> state) noexcept : m_state(std::move(state)) {}

JsonDocument::JsonDocument(JsonDocument&& other) noexcept = default;

JsonDocument& JsonDocument::operator=(JsonDocument&& other) noexcept = default;

JsonDocument::~JsonDocument() = default;

JsonValue JsonDocument::Root() const noexcept {
    NEXUM_ASSERT(m_state != nullptr);
    return JsonAccess::View(yyjson_doc_get_root(m_state->document.get()));
}

Result<JsonDocument> ReadJson(std::string_view text) {
    if (auto checked = CheckText(text); !checked) {
        return tl::unexpected(std::move(checked.error()));
    }
    return JsonAccess::Read(text);
}

} // namespace nexum::core
