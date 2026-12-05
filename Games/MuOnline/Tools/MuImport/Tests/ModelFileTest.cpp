// The opening of the model files (CA-05 of slice 3), from docs/specs/formatos/modelos-bmd.md of the knowledge
// center ("Começo do arquivo", "Leitura passo a passo" and "Modelo sintético completo"): the synthetic model
// in versions 0x0A and 0x0C, with the sizes and the SHA-256 the knowledge center gives; a file that is not a
// model; the version 0x0E, refused with its own reason (ADR 0045); and each other refusal with its exact
// reason.
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <doctest/doctest.h>

#include "MuImport/Formats/Model/ModelFile.hpp"
#include "Nexum/Core/Sha256.hpp"
#include "SyntheticModel.hpp"

namespace {

using Bytes = std::vector<std::byte>;
using muimport::formats::kMapCipherModelVersion;
using muimport::formats::kPlainModelVersion;
using muimport::formats::ModelFile;
using muimport::formats::ModelFileKind;
using muimport::formats::OpenModelFile;
using muimport::tests::kSyntheticBodySize;
using muimport::tests::MapCipherModelFile;
using muimport::tests::PlainModelFile;
using muimport::tests::SyntheticModelBody;

[[nodiscard]] Bytes Make(std::initializer_list<std::uint8_t> values) {
    Bytes bytes;
    for (const std::uint8_t value : values) {
        bytes.push_back(std::byte{value});
    }
    return bytes;
}

// The mark "BMD", the version and then the bytes given.
[[nodiscard]] Bytes Start(std::uint8_t version, std::initializer_list<std::uint8_t> after = {}) {
    Bytes bytes = Make({'B', 'M', 'D', version});
    const Bytes rest = Make(after);
    bytes.insert(bytes.end(), rest.begin(), rest.end());
    return bytes;
}

[[nodiscard]] std::string Hash(std::span<const std::byte> bytes) {
    return nexum::core::ToString(nexum::core::Sha256Of(bytes));
}

[[nodiscard]] Bytes FirstBytes(const Bytes& bytes, std::size_t count) {
    return {bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(count)};
}

[[nodiscard]] std::string Refusal(std::span<const std::byte> file) {
    const auto opened = OpenModelFile(file);
    REQUIRE_FALSE(opened.has_value());
    return opened.error().message;
}

[[nodiscard]] ModelFile Opened(std::span<const std::byte> file) {
    auto opened = OpenModelFile(file);
    REQUIRE(opened.has_value());
    return *opened;
}

// The reason of the version 0x0E, which ADR 0045 asks to be told apart from an unknown version.
constexpr std::string_view kTwoStageRefusal = "the model has the version 0x0E, which exists in the original "
                                              "game but the Nexum does not read yet (ADR 0045)";
constexpr std::int32_t kSmallestSize = std::numeric_limits<std::int32_t>::min();
constexpr std::int32_t kLargestSize = std::numeric_limits<std::int32_t>::max();

TEST_CASE(
    "[0003-CA-05] the body of the synthetic model has the size and the SHA-256 of the knowledge center") {
    const Bytes body = SyntheticModelBody();
    CHECK(body.size() == kSyntheticBodySize);
    CHECK(Hash(body) == "9ef9240ee3fc8536a4b3440827b0d61e9537e487f808f8f6dba4ac5df912254e");
}

TEST_CASE(
    "[0003-CA-05] the files of the synthetic model have the sizes and the SHA-256 of the knowledge center") {
    const Bytes body = SyntheticModelBody();
    const Bytes plain = PlainModelFile(body);
    const Bytes encrypted = MapCipherModelFile(body);
    CHECK(plain.size() == 402);
    CHECK(Hash(plain) == "b028919ccdb77f4adf29e88a593dc6e2406ccdb4ad65f3b8f597d44e5c653253");
    CHECK(encrypted.size() == 406);
    CHECK(Hash(encrypted) == "1a3d9b71b6c4f73b0c4460c4dfb2ff9248f7db9be045ad17579013d813d09aff");
}

TEST_CASE("[0003-CA-05] both versions of the synthetic model open to the same body of 398 bytes") {
    const Bytes body = SyntheticModelBody();

    const ModelFile plain = Opened(PlainModelFile(body));
    CHECK(plain.kind == ModelFileKind::Model);
    CHECK(plain.version == kPlainModelVersion);
    CHECK(plain.body == body);
    CHECK(plain.warnings.empty());

    const ModelFile encrypted = Opened(MapCipherModelFile(body));
    CHECK(encrypted.kind == ModelFileKind::Model);
    CHECK(encrypted.version == kMapCipherModelVersion);
    CHECK(encrypted.body == body);
    CHECK(encrypted.warnings.empty());
}

TEST_CASE("[0003-CA-05] a file that does not start with BMD is another content, not a failure") {
    for (const Bytes& file : {Bytes{}, Make({'B'}), Make({'B', 'M'}), Make({'b', 'm', 'd', 0x0A, 0, 0}),
                              Make({'X', 'B', 'M', 'D', 0x0A}), Make({0x00, 0x01, 0x02, 0x03, 0x04, 0x05})}) {
        CAPTURE(file.size());
        const ModelFile opened = Opened(file);
        CHECK(opened.kind == ModelFileKind::OtherContent);
        CHECK(opened.version == 0);
        CHECK(opened.body.empty());
        CHECK(opened.warnings.empty());
    }
}

TEST_CASE("[0003-CA-05] the version 0x0E is refused with a reason of its own (ADR 0045)") {
    // With and without the encrypted data that the version would have: the refusal comes before them.
    Bytes withData = Start(0x0E, {72, 0, 0, 0});
    withData.resize(withData.size() + 72);
    CHECK(Refusal(withData) == kTwoStageRefusal);
    CHECK(Refusal(Start(0x0E)) == kTwoStageRefusal);
}

TEST_CASE(
    "[0003-CA-05] an unknown version is refused, with a reason that is not the one of the version 0x0E") {
    struct Case {
        std::uint8_t version;
        std::string_view hex;
    };
    // With and without the 4 bytes that the version 0x0C would read as the size of its encrypted data.
    for (const Case& unknown :
         {Case{0x00, "00"}, Case{0x0B, "0B"}, Case{0x0D, "0D"}, Case{0x0F, "0F"}, Case{0xFF, "FF"}}) {
        CAPTURE(unknown.hex);
        const std::string reason = "the model has the unknown version 0x" + std::string(unknown.hex) +
                                   ": the Nexum reads only the versions 0x0A and 0x0C";
        CHECK(Refusal(Start(unknown.version, {38, 0, 0, 0})) == reason);
        CHECK(Refusal(Start(unknown.version)) == reason);
        CHECK(reason != kTwoStageRefusal);
    }
}

TEST_CASE("[0003-CA-05] a model cut before its version or before the size of its encrypted data is refused") {
    CHECK(Refusal(Make({'B', 'M', 'D'})) ==
          "the data is cut in the version: 1 byte from byte 3, but the data ends "
          "at byte 3");
    CHECK(Refusal(Start(kMapCipherModelVersion, {38, 0})) ==
          "the data is cut in the size of the encrypted data: 4 bytes from byte 4, but the data ends at byte "
          "6");
}

TEST_CASE(
    "[0003-CA-05] the size of the encrypted data goes from the header of the body to the end of the file") {
    const Bytes body = SyntheticModelBody();

    SUBCASE("smaller than the 38 bytes of the header of the body") {
        CHECK(Refusal(MapCipherModelFile(body, 37)) ==
              "the size of the encrypted data is 37, smaller than the 38 bytes of the header of the body");
        CHECK(Refusal(MapCipherModelFile(body, -1)) ==
              "the size of the encrypted data is -1, smaller than the 38 bytes of the header of the body");
        CHECK(Refusal(MapCipherModelFile(body, kSmallestSize)) ==
              "the size of the encrypted data is -2147483648, smaller than the 38 bytes of the header of the "
              "body");
    }

    SUBCASE("one byte more than the file has after it") {
        CHECK(Refusal(MapCipherModelFile(body, 399)) ==
              "the data is cut in the encrypted data: 399 bytes from byte 8, but the data ends at byte 406");
        CHECK(Refusal(MapCipherModelFile(body, kLargestSize)) ==
              "the data is cut in the encrypted data: 2147483647 bytes from byte 8, but the data ends at "
              "byte 406");
    }

    SUBCASE("exactly the header of the body") {
        const Bytes header = FirstBytes(body, 38);
        const ModelFile opened = Opened(MapCipherModelFile(header));
        CHECK(opened.body == header);
        CHECK(opened.warnings.empty());
    }
}

TEST_CASE("[0003-CA-05] the bytes of a version 0x0C after its encrypted data stay out of the body, with a "
          "warning") {
    const Bytes body = SyntheticModelBody();
    const ModelFile opened = Opened(MapCipherModelFile(body, 390));
    CHECK(opened.body == FirstBytes(body, 390));
    REQUIRE(opened.warnings.size() == 1);
    CHECK(opened.warnings[0] ==
          "the file has 8 bytes after the encrypted data, from byte 398, which are not part of the body");
}

TEST_CASE(
    "[0003-CA-05] a version 0x0A keeps in the body every byte after the version, without checking them") {
    // The bytes after the bones and a body too short for its header are for the reading of the body to judge.
    Bytes body = SyntheticModelBody();
    body.insert(body.end(), 4, std::byte{0x2A});
    CHECK(Opened(PlainModelFile(body)).body == body);
    CHECK(Opened(Start(kPlainModelVersion)).body.empty());
    CHECK(Opened(Start(kPlainModelVersion, {1, 2, 3})).body == Make({1, 2, 3}));
}

} // namespace
