#pragma once

// Writes binary data in the order a ByteReader reads it back: numbers in little-endian and runs of bytes, one
// after the other. The writer grows a buffer of its own, so there is no end to write past. It asks for memory
// as it grows, so it is meant for the tools and for loading, not for the hot path (INV-13).

#include <concepts>
#include <cstddef>
#include <span>
#include <type_traits>
#include <vector>

namespace nexum::core {

class ByteWriter {
public:
    // An integer of any size, the lowest byte first. A signed one is written as its two's complement.
    template <std::integral Value>
        requires(!std::same_as<Value, bool>)
    void Write(Value value) {
        using Bits = std::make_unsigned_t<Value>;
        const auto bits = static_cast<Bits>(value);
        for (std::size_t index = 0; index < sizeof(Bits); ++index) {
            m_bytes.push_back(static_cast<std::byte>(bits >> (index * 8U)));
        }
    }

    // A 32-bit float (IEEE 754) with all its bits, so a reader gets back the same value, -0 included.
    void WriteFloat(float value);

    void WriteBytes(std::span<const std::byte> bytes);

    [[nodiscard]] std::size_t Size() const noexcept { return m_bytes.size(); }
    [[nodiscard]] std::span<const std::byte> Bytes() const noexcept { return m_bytes; }

    // Gives the bytes away without copying them. The writer starts again empty.
    [[nodiscard]] std::vector<std::byte> TakeBytes() noexcept;

private:
    std::vector<std::byte> m_bytes;
};

} // namespace nexum::core
