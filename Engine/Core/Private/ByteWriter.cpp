#include "Nexum/Core/ByteWriter.hpp"

#include <bit>
#include <cstdint>
#include <utility>

namespace nexum::core {

void ByteWriter::WriteFloat(float value) {
    Write(std::bit_cast<std::uint32_t>(value));
}

void ByteWriter::WriteBytes(std::span<const std::byte> bytes) {
    m_bytes.insert(m_bytes.end(), bytes.begin(), bytes.end());
}

std::vector<std::byte> ByteWriter::TakeBytes() noexcept {
    return std::exchange(m_bytes, {});
}

} // namespace nexum::core
