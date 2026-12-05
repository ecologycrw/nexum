#pragma once

// A writer of JSON text (RFC 8259), for the part of the glTF that describes the model (GltfExport.cpp):
// objects, arrays, texts, whole numbers, floats and booleans, without spaces. The same calls always give the
// same text. The caller opens and closes each object and array, and names each member of an object before its
// value.

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace muimport::output {

class JsonWriter {
public:
    void BeginObject();
    void EndObject();
    void BeginArray();
    void EndArray();

    // The name of the next member of the object that is open.
    void Key(std::string_view key);

    // A text in UTF-8: the quotes, the backslash and the control characters are escaped, and the other bytes
    // stay as they are.
    void String(std::string_view text);
    void Unsigned(std::uint64_t value);
    // A finite float, with the fewest digits that read back as the same float.
    void Float(float value);
    void Bool(bool value);

    // The text written so far. Every object and array is closed.
    [[nodiscard]] std::string TakeText();

private:
    // The comma before a value, unless it is the first in its object or array, or comes after its name.
    void BeforeValue();
    void Begin(char opening);
    void End(char closing);

    std::string m_text;
    // For each object or array that is open, whether nothing was written in it yet.
    std::vector<bool> m_empty;
    bool m_afterKey = false;
};

} // namespace muimport::output
