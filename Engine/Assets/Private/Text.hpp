#pragma once

// The texts of the formats of the cache (ADR 0044): UTF-8 without control characters. A short text is a byte
// with its size and then the bytes; a long text, 2 bytes with its size, up to 4,096, and then the bytes.

#include <cstddef>
#include <string>
#include <string_view>

#include "Nexum/Core/ByteReader.hpp"
#include "Nexum/Core/ByteWriter.hpp"
#include "Nexum/Core/Result.hpp"

namespace nexum::assets {

// The longest short text: its size is one byte.
inline constexpr std::size_t kLongestShortText = 255;
// The longest long text. Its size has 2 bytes, but the formats keep it to the longest path that the tools of
// the cache accept.
inline constexpr std::size_t kLongestLongText = 4096;

// At most `longest` bytes of UTF-8 (RFC 3629) without control characters, which would reach a terminal when a
// tool shows the text. `what` names the text in the reason ("the name of bone 2").
[[nodiscard]] core::Result<void> CheckText(std::string_view text, std::size_t longest, std::string_view what);

// The size and the bytes, as they are: each format checks the content with CheckText, the same way for the
// writing and the reading.
[[nodiscard]] core::Result<std::string> ReadShortText(core::ByteReader& reader, std::string_view what);
[[nodiscard]] core::Result<std::string> ReadLongText(core::ByteReader& reader, std::string_view what);

// Only for a text that passed CheckText with kLongestShortText.
void WriteShortText(core::ByteWriter& writer, std::string_view text);
// Only for a text that passed CheckText with kLongestLongText.
void WriteLongText(core::ByteWriter& writer, std::string_view text);

} // namespace nexum::assets
