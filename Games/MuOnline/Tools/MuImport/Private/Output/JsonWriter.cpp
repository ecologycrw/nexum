#include "JsonWriter.hpp"

#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

#include "Nexum/Core/Assert.hpp"

namespace muimport::output {

namespace {

constexpr std::string_view kHexDigits = "0123456789abcdef";

// The first byte that is not a control character.
constexpr unsigned char kFirstPrintable = 0x20;

void AppendQuoted(std::string& text, std::string_view value) {
    text.push_back('"');
    for (const char unit : value) {
        const auto code = static_cast<unsigned char>(unit);
        if (unit == '"' || unit == '\\') {
            text.push_back('\\');
            text.push_back(unit);
        } else if (code < kFirstPrintable) {
            text += "\\u00";
            text.push_back(kHexDigits[code >> 4U]);
            text.push_back(kHexDigits[code & 0x0FU]);
        } else {
            text.push_back(unit);
        }
    }
    text.push_back('"');
}

} // namespace

void JsonWriter::BeforeValue() {
    if (m_afterKey) {
        m_afterKey = false;
        return;
    }
    if (m_empty.empty()) {
        // The value of the whole text.
        NEXUM_ASSERT(m_text.empty());
        return;
    }
    if (!m_empty.back()) {
        m_text.push_back(',');
    }
    m_empty.back() = false;
}

void JsonWriter::Begin(char opening) {
    BeforeValue();
    m_text.push_back(opening);
    m_empty.push_back(true);
}

void JsonWriter::End(char closing) {
    NEXUM_ASSERT(!m_empty.empty() && !m_afterKey);
    m_empty.pop_back();
    m_text.push_back(closing);
}

void JsonWriter::BeginObject() {
    Begin('{');
}

void JsonWriter::EndObject() {
    End('}');
}

void JsonWriter::BeginArray() {
    Begin('[');
}

void JsonWriter::EndArray() {
    End(']');
}

void JsonWriter::Key(std::string_view key) {
    NEXUM_ASSERT(!m_afterKey);
    BeforeValue();
    AppendQuoted(m_text, key);
    m_text.push_back(':');
    m_afterKey = true;
}

void JsonWriter::String(std::string_view text) {
    BeforeValue();
    AppendQuoted(m_text, text);
}

void JsonWriter::Unsigned(std::uint64_t value) {
    BeforeValue();
    std::array<char, 20> digits{};
    const auto written = std::to_chars(digits.data(), digits.data() + digits.size(), value);
    NEXUM_ASSERT(written.ec == std::errc{});
    m_text.append(digits.data(), written.ptr);
}

void JsonWriter::Float(float value) {
    NEXUM_ASSERT(std::isfinite(value));
    BeforeValue();
    // The shortest form of a float has at most 9 digits, the sign, the point and the exponent.
    std::array<char, 32> digits{};
    const auto written = std::to_chars(digits.data(), digits.data() + digits.size(), value);
    NEXUM_ASSERT(written.ec == std::errc{});
    m_text.append(digits.data(), written.ptr);
}

void JsonWriter::Bool(bool value) {
    BeforeValue();
    m_text += value ? "true" : "false";
}

std::string JsonWriter::TakeText() {
    NEXUM_ASSERT(m_empty.empty() && !m_afterKey);
    return std::exchange(m_text, std::string{});
}

} // namespace muimport::output
