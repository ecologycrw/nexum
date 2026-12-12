#pragma once

#include <cstddef>
#include <optional>
#include <string_view>

#include "Nexum/Platform/Input.hpp"

namespace nexum::platform {

// The first byte of the character at which `text` stops being UTF-8 (RFC 3629), or nothing when all of it is.
[[nodiscard]] std::optional<std::size_t> FindNotUtf8(std::string_view text) noexcept;

// The first piece of a text in UTF-8: as many of its whole characters as fit in a TypedText, and never part
// of one. The rest of the text starts after the piece's size.
[[nodiscard]] TypedText FirstTypedPiece(std::string_view text) noexcept;

} // namespace nexum::platform
