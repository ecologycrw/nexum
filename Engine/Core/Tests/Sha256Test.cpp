#include <array>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <doctest/doctest.h>

#include "Nexum/Core/Sha256.hpp"

using nexum::core::Sha256;
using nexum::core::Sha256Digest;
using nexum::core::Sha256Of;

namespace {

[[nodiscard]] std::span<const std::byte> BytesOf(std::string_view text) noexcept {
    return std::as_bytes(std::span{text});
}

[[nodiscard]] std::string HexOf(std::string_view text) {
    return ToString(Sha256Of(BytesOf(text)));
}

// The bytes 0, 1, 2, ... up to the count, which wrap at 256.
[[nodiscard]] std::vector<std::byte> CountingBytes(std::size_t count) {
    std::vector<std::byte> bytes(count);
    for (std::size_t index = 0; index < count; ++index) {
        bytes[index] = static_cast<std::byte>(index);
    }
    return bytes;
}

} // namespace

TEST_CASE("[0003-CA-08] SHA-256 gives the published test values") {
    // FIPS 180-2, appendix B: B.1 (one block) and B.2 (two blocks).
    CHECK(HexOf("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(HexOf("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") ==
          "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    // The empty message: Len = 0 of SHA256ShortMsg.rsp, in the test vectors of the NIST (CAVP).
    CHECK(HexOf("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
}

TEST_CASE("[0003-CA-08] SHA-256 of one million letters a, fed in parts of every size") {
    // FIPS 180-2, appendix B.3. The parts of 1, 63, 64 and 65 bytes cross the edges of the 64-byte blocks in
    // every way, and one part of a million is the message at once.
    constexpr std::string_view kExpected = "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0";
    const std::vector<std::byte> letters(1'000'000, std::byte{'a'});

    for (const std::size_t partSize :
         {std::size_t{1}, std::size_t{63}, std::size_t{64}, std::size_t{65}, std::size_t{1'000'000}}) {
        CAPTURE(partSize);
        Sha256 hash;
        std::span<const std::byte> rest{letters};
        while (!rest.empty()) {
            const std::size_t size = rest.size() < partSize ? rest.size() : partSize;
            hash.Add(rest.first(size));
            rest = rest.subspan(size);
        }
        CHECK(ToString(hash.Value()) == kExpected);
    }
}

TEST_CASE("[0003-CA-08] SHA-256 pads the messages around the edge of a block") {
    // A message of up to 55 bytes keeps its padding in one block; from 56 bytes, the length goes to a block
    // of its own. The values were computed with the hashlib of Python, another implementation, on the bytes
    // 0, 1, 2, ...
    struct Case {
        std::size_t size;
        std::string_view digest;
    };
    constexpr std::array kCases{
        Case{55, "463eb28e72f82e0a96c0a4cc53690c571281131f672aa229e0d45ae59b598b59"},
        Case{56, "da2ae4d6b36748f2a318f23e7ab1dfdf45acdc9d049bd80e59de82a60895f562"},
        Case{63, "29af2686fd53374a36b0846694cc342177e428d1647515f078784d69cdb9e488"},
        Case{64, "fdeab9acf3710362bd2658cdc9a29e8f9c757fcf9811603a8c447cd1d9151108"},
        Case{65, "4bfd2c8b6f1eec7a2afeb48b934ee4b2694182027e6d0fc075074f2fabb31781"},
        Case{119, "da18797ed7c3a777f0847f429724a2d8cd5138e6ed2895c3fa1a6d39d18f7ec6"},
        Case{120, "f52b23db1fbb6ded89ef42a23ce0c8922c45f25c50b568a93bf1c075420bbb7c"},
        Case{127, "92ca0fa6651ee2f97b884b7246a562fa71250fedefe5ebf270d31c546bfea976"},
        Case{128, "471fb943aa23c511f6f72f8d1652d9c880cfa392ad80503120547703e56a2be5"},
    };
    for (const Case& testCase : kCases) {
        CAPTURE(testCase.size);
        CHECK(ToString(Sha256Of(CountingBytes(testCase.size))) == testCase.digest);
    }
    // A message of two and a half blocks, also from hashlib.
    CHECK(HexOf("abcdefghbcdefghicdefghijdefghijkefghijklfghijklmghijklmnhijklmnoijklmnopjklmnopqklmnopqrlmno"
                "pqrsmnopqr"
                "stnopqrstu") == "cf5b16a778af8380036ce59e7b0492370b249b11e8f07a51afac45037afee9d1");
}

TEST_CASE("[0003-CA-08] the digest so far does not end the SHA-256") {
    Sha256 hash;
    hash.Add(BytesOf("ab"));
    CHECK(hash.Value() == Sha256Of(BytesOf("ab")));
    CHECK(hash.Value() == hash.Value());

    hash.Add(BytesOf(""));
    hash.Add(BytesOf("c"));
    CHECK(ToString(hash.Value()) == HexOf("abc"));
}

TEST_CASE("[0003-CA-08] the digest is written as 64 lowercase hexadecimal digits, in byte order") {
    Sha256Digest digest;
    digest.bytes[0] = std::byte{0x0A};
    digest.bytes[1] = std::byte{0xF0};
    digest.bytes[31] = std::byte{0xFF};

    const std::string text = ToString(digest);

    CHECK(text.size() == 64);
    CHECK(text.starts_with("0af000"));
    CHECK(text.ends_with("00ff"));
    CHECK(Sha256Digest{} != digest);
}
