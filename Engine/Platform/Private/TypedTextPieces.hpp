#pragma once

#include <string_view>

#include "Nexum/Platform/Input.hpp"

namespace nexum::platform {

// The first piece of a text in UTF-8: as many of its whole characters as fit in a TypedText, and never part
// of one. The rest of the text starts after the piece's size.
[[nodiscard]] TypedText FirstTypedPiece(std::string_view text) noexcept;

} // namespace nexum::platform
