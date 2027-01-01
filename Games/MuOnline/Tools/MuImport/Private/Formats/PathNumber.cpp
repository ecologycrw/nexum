#include "MuImport/Formats/PathNumber.hpp"

#include <charconv>
#include <cstddef>
#include <memory>
#include <system_error>

namespace muimport::formats {

std::optional<std::uint32_t> TakePathNumber(std::string_view& text) noexcept {
    // from_chars reads every digit between two pointers, and takes neither a sign nor a space before them.
    const char* const first = std::to_address(text.begin());
    std::uint32_t number = 0;
    const auto [end, error] = std::from_chars(first, std::to_address(text.end()), number);
    if (error != std::errc{}) {
        return std::nullopt;
    }
    const auto length = static_cast<std::size_t>(end - first);
    if (length > 1 && text.front() == '0') {
        return std::nullopt;
    }
    text.remove_prefix(length);
    return number;
}

} // namespace muimport::formats
