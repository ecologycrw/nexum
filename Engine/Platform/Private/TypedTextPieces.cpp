#include "TypedTextPieces.hpp"

#include <algorithm>
#include <cstdint>

#include "Nexum/Core/Utf8.hpp"

namespace nexum::platform {

TypedText FirstTypedPiece(std::string_view text) noexcept {
    std::size_t size = 0;
    while (size < text.size()) {
        const std::size_t length = core::Utf8CharacterAt(text, size).length;
        if (length == 0 || size + length > TypedText::kCapacity) {
            break;
        }
        size += length;
    }
    TypedText piece;
    std::ranges::copy(text.substr(0, size), piece.bytes.begin());
    piece.size = static_cast<std::uint8_t>(size);
    return piece;
}

} // namespace nexum::platform
