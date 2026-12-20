#pragma once

// The JSON reader of the engine (docs/adr/0050-dados-dos-personagens-e-dos-monstros.md): it reads a text of
// up to 1 MiB into a document of values, in the strict JSON of RFC 8259, and refuses everything else with the
// reason and the line and column. The text comes from outside (INV-12), so the reader checks it before the
// library sees it, and the library stays behind this header (INV-10). No function throws (INV-14).

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>

#include "Nexum/Core/Result.hpp"

namespace nexum::core {

// The largest text the reader takes, in bytes: 1 MiB.
inline constexpr std::size_t kJsonMaxBytes = std::size_t{1} << 20U;

// What a value of JSON is.
enum class JsonKind : std::uint8_t { Null, Boolean, Number, Text, List, Object };

class JsonItems;
class JsonMembers;

// A view of one value of a document. It lives as long as its document, which owns the memory it points to.
class JsonValue {
public:
    [[nodiscard]] JsonKind Kind() const noexcept;
    // True or false, when the value is one of them.
    [[nodiscard]] std::optional<bool> AsBoolean() const noexcept;
    // Any number, always finite: the reader refuses a number that does not fit in a finite double.
    [[nodiscard]] std::optional<double> AsNumber() const noexcept;
    // A number written as an integer, without a fraction and without an exponent, that fits in 64 bits with a
    // sign. A number such as 2.0 or 1e2 is not one.
    [[nodiscard]] std::optional<std::int64_t> AsInteger() const noexcept;
    // A text, in UTF-8, with its escapes already read. It may hold the character U+0000, written as \u0000.
    [[nodiscard]] std::optional<std::string_view> AsText() const noexcept;
    // The member of an object called `name`. Nothing when the value is not an object or has no such member;
    // an object never has two members with the same name.
    [[nodiscard]] std::optional<JsonValue> Member(std::string_view name) const noexcept;
    // The members of an object in the order of the text; none when the value is not an object.
    [[nodiscard]] JsonMembers Members() const noexcept;
    // The items of a list in order; none when the value is not a list.
    [[nodiscard]] JsonItems Items() const noexcept;

private:
    friend struct JsonAccess;

    // The value of the library, which this header does not name (INV-10).
    explicit JsonValue(const void* value) noexcept : m_value(value) {}

    const void* m_value;
};

// One member of an object: its name, with its escapes already read, and its value.
struct JsonMember {
    std::string_view name;
    JsonValue value;
};

// The items of a list, walked one after the other by a for over the range.
class JsonItems {
public:
    class Iterator {
    public:
        Iterator() = default;

        [[nodiscard]] JsonValue operator*() const noexcept;
        Iterator& operator++() noexcept;
        Iterator operator++(int) noexcept;

        // The items left until the end tell where an iterator is.
        [[nodiscard]] friend bool operator==(const Iterator& left, const Iterator& right) noexcept {
            return left.m_left == right.m_left;
        }

    private:
        friend struct JsonAccess;

        const void* m_at = nullptr;
        std::size_t m_left = 0;
    };

    [[nodiscard]] Iterator begin() const noexcept;
    [[nodiscard]] Iterator end() const noexcept;
    [[nodiscard]] std::size_t size() const noexcept { return m_size; }
    [[nodiscard]] bool empty() const noexcept { return m_size == 0; }

private:
    friend struct JsonAccess;

    const void* m_first = nullptr;
    std::size_t m_size = 0;
};

// The members of an object, walked in the order of the text by a for over the range.
class JsonMembers {
public:
    class Iterator {
    public:
        Iterator() = default;

        [[nodiscard]] JsonMember operator*() const noexcept;
        Iterator& operator++() noexcept;
        Iterator operator++(int) noexcept;

        // The members left until the end tell where an iterator is.
        [[nodiscard]] friend bool operator==(const Iterator& left, const Iterator& right) noexcept {
            return left.m_left == right.m_left;
        }

    private:
        friend struct JsonAccess;

        const void* m_name = nullptr;
        std::size_t m_left = 0;
    };

    [[nodiscard]] Iterator begin() const noexcept;
    [[nodiscard]] Iterator end() const noexcept;
    [[nodiscard]] std::size_t size() const noexcept { return m_size; }
    [[nodiscard]] bool empty() const noexcept { return m_size == 0; }

private:
    friend struct JsonAccess;

    const void* m_firstName = nullptr;
    std::size_t m_size = 0;
};

// A text read as JSON. It owns the memory of every value, and moving it keeps the views of its values valid.
class JsonDocument {
public:
    JsonDocument(JsonDocument&& other) noexcept;
    JsonDocument& operator=(JsonDocument&& other) noexcept;
    JsonDocument(const JsonDocument&) = delete;
    JsonDocument& operator=(const JsonDocument&) = delete;
    ~JsonDocument();

    // The value the text is made of.
    [[nodiscard]] JsonValue Root() const noexcept;

private:
    struct State;
    friend struct JsonAccess;

    explicit JsonDocument(std::unique_ptr<State> state) noexcept;

    std::unique_ptr<State> m_state;
};

// Reads `text` as JSON. Before the library, the text has at most kJsonMaxBytes and is UTF-8 without the byte
// 0. Then it is strict JSON: no comments, no comma before the end of a list or an object, no NaN or infinity,
// no number beyond a finite double and no object with two members of the same name. A refusal says why and,
// when the cause has a place, its line and column, both counted from 1, the column in characters of UTF-8.
[[nodiscard]] Result<JsonDocument> ReadJson(std::string_view text);

} // namespace nexum::core
