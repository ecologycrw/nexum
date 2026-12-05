#include "Nexum/Core/ByteReader.hpp"

#include <bit>
#include <cstdint>
#include <string>

namespace nexum::core {

namespace {

// "1 byte", "2 bytes".
[[nodiscard]] std::string Counted(std::size_t count, std::string_view noun) {
    return std::to_string(count) + " " + std::string(noun) + (count == 1 ? "" : "s");
}

[[nodiscard]] Error CutError(std::string_view what, const std::string& needed, std::size_t offset,
                             std::size_t end) {
    return Error{"the data is cut in " + std::string(what) + ": " + needed + " from byte " +
                 std::to_string(offset) + ", but the data ends at byte " + std::to_string(end)};
}

} // namespace

Result<float> ByteReader::ReadFloat(std::string_view what) {
    auto bits = Read<std::uint32_t>(what);
    if (!bits) {
        return tl::unexpected(bits.error());
    }
    return std::bit_cast<float>(*bits);
}

Result<std::span<const std::byte>> ByteReader::ReadBytes(std::size_t count, std::string_view what) {
    return Take(count, what);
}

Result<ByteReader> ByteReader::ReadPart(std::size_t count, std::string_view what) {
    const std::size_t start = Offset();
    auto bytes = Take(count, what);
    if (!bytes) {
        return tl::unexpected(bytes.error());
    }
    return ByteReader{*bytes, start};
}

Result<void> ByteReader::Skip(std::size_t count, std::string_view what) {
    auto bytes = Take(count, what);
    if (!bytes) {
        return tl::unexpected(bytes.error());
    }
    return {};
}

Result<void> ByteReader::CheckFits(std::size_t count, std::size_t itemSize, std::string_view what) const {
    // Divided, not multiplied: a count read from the data could make the product wrap around.
    if (itemSize != 0 && count > Remaining() / itemSize) {
        return tl::unexpected(CutError(what, Counted(count, "item") + " of " + Counted(itemSize, "byte"),
                                       Offset(), m_start + m_bytes.size()));
    }
    return {};
}

Result<void> ByteReader::CheckEnd() const {
    if (!AtEnd()) {
        return MakeError("the data has " + Counted(Remaining(), "byte") + " too many, from byte " +
                         std::to_string(Offset()));
    }
    return {};
}

Result<std::span<const std::byte>> ByteReader::Take(std::size_t count, std::string_view what) {
    if (count > Remaining()) {
        return tl::unexpected(CutError(what, Counted(count, "byte"), Offset(), m_start + m_bytes.size()));
    }
    const auto bytes = m_bytes.subspan(m_read, count);
    m_read += count;
    return bytes;
}

} // namespace nexum::core
