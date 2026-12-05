#include "Nexum/Core/Sha256.hpp"

#include <algorithm>
#include <bit>
#include <string_view>

namespace nexum::core {

namespace {

using State = std::array<std::uint32_t, 8>;
using Block = std::span<const std::byte, Sha256::kBlockSize>;
using Schedule = std::array<std::uint32_t, 64>;

// The 64 round constants: the first 32 bits of the fractional parts of the cube roots of the first 64 primes
// (FIPS 180-4, 4.2.2).
constexpr std::array<std::uint32_t, 64> kRoundConstants{
    0x428A2F98U, 0x71374491U, 0xB5C0FBCFU, 0xE9B5DBA5U, 0x3956C25BU, 0x59F111F1U, 0x923F82A4U, 0xAB1C5ED5U,
    0xD807AA98U, 0x12835B01U, 0x243185BEU, 0x550C7DC3U, 0x72BE5D74U, 0x80DEB1FEU, 0x9BDC06A7U, 0xC19BF174U,
    0xE49B69C1U, 0xEFBE4786U, 0x0FC19DC6U, 0x240CA1CCU, 0x2DE92C6FU, 0x4A7484AAU, 0x5CB0A9DCU, 0x76F988DAU,
    0x983E5152U, 0xA831C66DU, 0xB00327C8U, 0xBF597FC7U, 0xC6E00BF3U, 0xD5A79147U, 0x06CA6351U, 0x14292967U,
    0x27B70A85U, 0x2E1B2138U, 0x4D2C6DFCU, 0x53380D13U, 0x650A7354U, 0x766A0ABBU, 0x81C2C92EU, 0x92722C85U,
    0xA2BFE8A1U, 0xA81A664BU, 0xC24B8B70U, 0xC76C51A3U, 0xD192E819U, 0xD6990624U, 0xF40E3585U, 0x106AA070U,
    0x19A4C116U, 0x1E376C08U, 0x2748774CU, 0x34B0BCB5U, 0x391C0CB3U, 0x4ED8AA4AU, 0x5B9CCA4FU, 0x682E6FF3U,
    0x748F82EEU, 0x78A5636FU, 0x84C87814U, 0x8CC70208U, 0x90BEFFFAU, 0xA4506CEBU, 0xBEF9A3F7U, 0xC67178F2U};

// The padding ends each message with the length in bits in the last 8 bytes of a block (FIPS 180-4, 5.1.1).
constexpr std::size_t kLengthOffset = Sha256::kBlockSize - 8;

[[nodiscard]] std::uint32_t ReadBigEndian32(std::span<const std::byte, 4> bytes) noexcept {
    return (std::to_integer<std::uint32_t>(bytes[0]) << 24U) |
           (std::to_integer<std::uint32_t>(bytes[1]) << 16U) |
           (std::to_integer<std::uint32_t>(bytes[2]) << 8U) | std::to_integer<std::uint32_t>(bytes[3]);
}

// The 64 words of one block: its 16 words and 48 mixed from them (FIPS 180-4, 6.2.2, step 1).
[[nodiscard]] Schedule ScheduleOf(Block block) noexcept {
    Schedule words{};
    for (std::size_t index = 0; index < 16; ++index) {
        words[index] = ReadBigEndian32(block.subspan(index * 4).first<4>());
    }
    for (std::size_t index = 16; index < words.size(); ++index) {
        const std::uint32_t older = words[index - 15];
        const std::uint32_t newer = words[index - 2];
        const std::uint32_t sigma0 = std::rotr(older, 7) ^ std::rotr(older, 18) ^ (older >> 3U);
        const std::uint32_t sigma1 = std::rotr(newer, 17) ^ std::rotr(newer, 19) ^ (newer >> 10U);
        words[index] = words[index - 16] + sigma0 + words[index - 7] + sigma1;
    }
    return words;
}

// Mixes one block into the state (FIPS 180-4, 6.2.2, steps 2 to 4).
void CompressBlock(State& state, Block block) noexcept {
    const Schedule words = ScheduleOf(block);
    State working = state;
    auto& [a, b, c, d, e, f, g, h] = working;
    for (std::size_t round = 0; round < words.size(); ++round) {
        const std::uint32_t sum1 = std::rotr(e, 6) ^ std::rotr(e, 11) ^ std::rotr(e, 25);
        const std::uint32_t choice = (e & f) ^ (~e & g);
        const std::uint32_t first = h + sum1 + choice + kRoundConstants[round] + words[round];
        const std::uint32_t sum0 = std::rotr(a, 2) ^ std::rotr(a, 13) ^ std::rotr(a, 22);
        const std::uint32_t majority = (a & b) ^ (a & c) ^ (b & c);
        const std::uint32_t second = sum0 + majority;
        h = g;
        g = f;
        f = e;
        e = d + first;
        d = c;
        c = b;
        b = a;
        a = first + second;
    }
    for (std::size_t index = 0; index < state.size(); ++index) {
        state[index] += working[index];
    }
}

} // namespace

void Sha256::Add(std::span<const std::byte> bytes) noexcept {
    m_messageBytes += bytes.size();
    while (!bytes.empty()) {
        const std::size_t count = std::min(bytes.size(), kBlockSize - m_blockUsed);
        std::ranges::copy(bytes.first(count), std::span{m_block}.subspan(m_blockUsed).begin());
        m_blockUsed += count;
        bytes = bytes.subspan(count);
        if (m_blockUsed == kBlockSize) {
            CompressBlock(m_state, m_block);
            m_blockUsed = 0;
        }
    }
}

Sha256Digest Sha256::Value() const noexcept {
    // The padding goes into a copy, so this hash can go on: the bit 1, the zeros up to the length, and the
    // length of the message in bits, big-endian (FIPS 180-4, 5.1.1).
    Sha256 padded = *this;
    const std::uint64_t messageBits = m_messageBytes * 8U;

    constexpr std::array<std::byte, 1> kEndMark{std::byte{0x80}};
    padded.Add(kEndMark);

    constexpr std::array<std::byte, kBlockSize> kZeros{};
    const std::size_t zeroCount = padded.m_blockUsed <= kLengthOffset
                                      ? kLengthOffset - padded.m_blockUsed
                                      : kBlockSize - padded.m_blockUsed + kLengthOffset;
    padded.Add(std::span{kZeros}.first(zeroCount));

    std::array<std::byte, 8> length{};
    for (std::size_t index = 0; index < length.size(); ++index) {
        length[index] = static_cast<std::byte>(messageBits >> ((length.size() - 1 - index) * 8U));
    }
    padded.Add(length);

    Sha256Digest digest;
    for (std::size_t word = 0; word < padded.m_state.size(); ++word) {
        for (std::size_t part = 0; part < 4; ++part) {
            digest.bytes[(word * 4) + part] =
                static_cast<std::byte>(padded.m_state[word] >> ((3 - part) * 8U));
        }
    }
    return digest;
}

Sha256Digest Sha256Of(std::span<const std::byte> bytes) noexcept {
    Sha256 hash;
    hash.Add(bytes);
    return hash.Value();
}

std::string ToString(const Sha256Digest& digest) {
    constexpr std::string_view kDigits = "0123456789abcdef";
    std::string text;
    text.reserve(digest.bytes.size() * 2);
    for (const std::byte value : digest.bytes) {
        const auto number = std::to_integer<std::size_t>(value);
        text.push_back(kDigits[number >> 4U]);
        text.push_back(kDigits[number & 0x0FU]);
    }
    return text;
}

} // namespace nexum::core
