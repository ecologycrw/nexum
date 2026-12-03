#pragma once

// Reads binary data of outside origin: numbers in little-endian and runs of bytes, one after the other. Every
// access first checks the bytes that are left, and a read that does not fit gives an error with the place
// instead of reading past the end (INV-12). The bytes are read one by one, never cast to a struct, so the
// result is the same on every system.

#include <concepts>
#include <cstddef>
#include <span>
#include <string_view>
#include <type_traits>

#include "Nexum/Core/Result.hpp"

namespace nexum::core {

class ByteReader {
public:
    explicit constexpr ByteReader(std::span<const std::byte> bytes) noexcept : m_bytes(bytes) {}

    // Where the next read starts, counted from the first byte of the whole data, also in a part.
    [[nodiscard]] std::size_t Offset() const noexcept { return m_start + m_read; }
    [[nodiscard]] std::size_t Remaining() const noexcept { return m_bytes.size() - m_read; }
    [[nodiscard]] bool AtEnd() const noexcept { return m_read == m_bytes.size(); }

    // Each read names what it reads ("the bone count"), so the error says where the data is cut. A read that
    // fails moves nothing.

    // An integer of any size, the lowest byte first. A signed one is read as its two's complement.
    template <std::integral Value>
        requires(!std::same_as<Value, bool>)
    [[nodiscard]] Result<Value> Read(std::string_view what) {
        auto bytes = Take(sizeof(Value), what);
        if (!bytes) {
            return tl::unexpected(bytes.error());
        }
        using Bits = std::make_unsigned_t<Value>;
        Bits bits = 0;
        for (std::size_t index = sizeof(Bits); index > 0; --index) {
            bits = static_cast<Bits>((bits << 8U) | std::to_integer<Bits>((*bytes)[index - 1]));
        }
        return static_cast<Value>(bits);
    }

    // A 32-bit float (IEEE 754) exactly as the bytes give it, infinities and NaN included: whether they are
    // accepted is the decision of the format.
    [[nodiscard]] Result<float> ReadFloat(std::string_view what);

    // The next bytes, without copying them. They stay valid as long as the data.
    [[nodiscard]] Result<std::span<const std::byte>> ReadBytes(std::size_t count, std::string_view what);

    // The next bytes as a reader of their own, for a part of known size (a block). Its offsets still count
    // from the first byte of the whole data, so its errors give the place in the file.
    [[nodiscard]] Result<ByteReader> ReadPart(std::size_t count, std::string_view what);

    [[nodiscard]] Result<void> Skip(std::size_t count, std::string_view what);

    // Whether `count` items of `itemSize` bytes each fit in the bytes that are left. A reader checks this
    // before it reserves memory for a count it read, so the data never asks for more memory than it can fill.
    [[nodiscard]] Result<void> CheckFits(std::size_t count, std::size_t itemSize,
                                         std::string_view what) const;

    // Refuses the bytes left over after the last read.
    [[nodiscard]] Result<void> CheckEnd() const;

private:
    constexpr ByteReader(std::span<const std::byte> bytes, std::size_t start) noexcept
        : m_bytes(bytes), m_start(start) {}

    [[nodiscard]] Result<std::span<const std::byte>> Take(std::size_t count, std::string_view what);

    std::span<const std::byte> m_bytes;
    // The offset of the first byte of m_bytes in the whole data: 0, except in a part.
    std::size_t m_start = 0;
    std::size_t m_read = 0;
};

} // namespace nexum::core
