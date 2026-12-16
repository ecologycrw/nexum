#pragma once

// SHA-256 (FIPS 180-4), written here instead of taken from a library: the importer and the arrangement of the
// authoring tools only need to know whether a file changed, and the algorithm is short and checked against
// the published test values. Nothing is allocated, so a file of any size is hashed in parts with the same
// memory.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace nexum::core {

// The 32 bytes of a SHA-256 digest, in the order the standard writes them.
struct Sha256Digest {
    std::array<std::byte, 32> bytes{};

    friend bool operator==(const Sha256Digest&, const Sha256Digest&) = default;
};

class Sha256 {
public:
    static constexpr std::size_t kBlockSize = 64;

    // Adds the bytes to the message. The message may be fed in parts of any size, including empty ones.
    void Add(std::span<const std::byte> bytes) noexcept;

    // The digest of the bytes added so far. It does not end the hash: more bytes may be added afterwards.
    [[nodiscard]] Sha256Digest Value() const noexcept;

private:
    // The first state of the standard: the first 32 bits of the fractional parts of the square roots of the
    // first 8 primes (FIPS 180-4, 5.3.3).
    std::array<std::uint32_t, 8> m_state{0x6A09E667U, 0xBB67AE85U, 0x3C6EF372U, 0xA54FF53AU,
                                         0x510E527FU, 0x9B05688CU, 0x1F83D9ABU, 0x5BE0CD19U};
    std::array<std::byte, kBlockSize> m_block{};
    std::size_t m_blockUsed = 0;
    // The message length is counted in bytes. The standard allows up to 2^64 - 1 bits, which is 2^61 bytes:
    // far more than any file the engine reads.
    std::uint64_t m_messageBytes = 0;
};

[[nodiscard]] Sha256Digest Sha256Of(std::span<const std::byte> bytes) noexcept;

// The digest as 64 lowercase hexadecimal digits, as the standard and the central write it.
[[nodiscard]] std::string ToString(const Sha256Digest& digest);

} // namespace nexum::core
