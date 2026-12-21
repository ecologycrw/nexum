#pragma once

// Data tables of the tests of the check and of the import (CA-07 of slice 7), written as TableCheckTest.cpp
// and TableQuantityTest.cpp write them, with the sizes of the table of the profiles of the plan of slice 7:
// the records are the bytes 0, 1, 2... going around after 255, and each stored checksum was computed before
// the tests by an implementation of the checksum of its own, in Python, from the description alone (the
// commits of T13 and T14 of slice 7).

#include <cstddef>
#include <cstdint>
#include <vector>

namespace muimport::tests {

// 0, 1, 2... as many bytes as asked, going around after 255.
[[nodiscard]] inline std::vector<std::byte> CountingBytes(std::size_t count) {
    std::vector<std::byte> bytes;
    bytes.reserve(count);
    for (std::size_t index = 0; index < count; ++index) {
        bytes.push_back(static_cast<std::byte>(index % 256));
    }
    return bytes;
}

// An integer of 32 bits, the lowest byte first.
inline void AppendU32(std::vector<std::byte>& bytes, std::uint32_t value) {
    for (unsigned shift = 0; shift < 32U; shift += 8U) {
        bytes.push_back(static_cast<std::byte>((value >> shift) & 0xFFU));
    }
}

// The checksum of the 10,000 counting bytes with the key 0x2BC1 of the FilterName.
inline constexpr std::uint32_t kFilterNameChecksum = 0xFBD1B12AU;

// A FilterName the same as its profile: 10,000 counting bytes and their checksum, 10,004 bytes.
[[nodiscard]] inline std::vector<std::byte> FilterNameFile() {
    std::vector<std::byte> file = CountingBytes(10'000);
    AppendU32(file, kFilterNameChecksum);
    return file;
}

// The checksum of the 7,040 counting bytes with the key 0xA2F1 of the ItemSetOption.
inline constexpr std::uint32_t kItemSetOptionChecksum = 0x659DDA96U;

// An ItemSetOption of the size of its profile, 7,044 bytes: 7,040 counting bytes and the checksum `stored`.
[[nodiscard]] inline std::vector<std::byte> ItemSetOptionFile(std::uint32_t stored) {
    std::vector<std::byte> file = CountingBytes(7'040);
    AppendU32(file, stored);
    return file;
}

// The checksum of the 158 records of 158 counting bytes of the BuffEffect, with the key 0xE2F1.
inline constexpr std::uint32_t kBuffEffectChecksum = 0x47AA9693U;

// A BuffEffect the same as its profile, with N = 158: 4 + 158 × 158 + 4 = 24,972 bytes.
[[nodiscard]] inline std::vector<std::byte> BuffEffectFile() {
    std::vector<std::byte> file;
    AppendU32(file, 158);
    const std::vector<std::byte> records = CountingBytes(std::size_t{158} * 158);
    file.insert(file.end(), records.begin(), records.end());
    AppendU32(file, kBuffEffectChecksum);
    return file;
}

// A path of the camera with 10 points, the same as the profile CWScript: the signature 43 57 53 00, the count
// and 10 records of 28 bytes, 288 bytes.
[[nodiscard]] inline std::vector<std::byte> CameraPathFile() {
    std::vector<std::byte> file{std::byte{0x43}, std::byte{0x57}, std::byte{0x53}, std::byte{0x00}};
    AppendU32(file, 10);
    const std::vector<std::byte> records = CountingBytes(std::size_t{10} * 28);
    file.insert(file.end(), records.begin(), records.end());
    return file;
}

// A Gate of `size` counting bytes; the profile has 7,168, and no checksum.
[[nodiscard]] inline std::vector<std::byte> GateFile(std::size_t size) {
    return CountingBytes(size);
}

} // namespace muimport::tests
