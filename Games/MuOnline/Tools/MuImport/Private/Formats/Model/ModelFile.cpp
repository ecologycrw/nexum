#include "MuImport/Formats/Model/ModelFile.hpp"

#include <algorithm>
#include <array>
#include <string_view>

#include "MuImport/Formats/Crypto/MapCipher.hpp"
#include "Nexum/Core/ByteReader.hpp"

namespace muimport::formats {

namespace {

using nexum::core::ByteReader;
using nexum::core::MakeError;
using nexum::core::Result;

// The mark of a model (docs/specs/formatos/modelos-bmd.md, "Começo do arquivo", of the knowledge center).
constexpr std::array<std::byte, 3> kModelMark{std::byte{'B'}, std::byte{'M'}, std::byte{'D'}};

[[nodiscard]] bool StartsWithModelMark(std::span<const std::byte> file) noexcept {
    return file.size() >= kModelMark.size() && std::equal(kModelMark.begin(), kModelMark.end(), file.begin());
}

// The version as the knowledge center writes it: "0x0A".
[[nodiscard]] std::string VersionText(std::uint8_t version) {
    constexpr std::string_view kDigits = "0123456789ABCDEF";
    const auto high = static_cast<std::size_t>(version / 16U);
    const auto low = static_cast<std::size_t>(version % 16U);
    return std::string("0x") + kDigits[high] + kDigits[low];
}

[[nodiscard]] ModelFile Model(std::uint8_t version, std::span<const std::byte> body) {
    ModelFile model;
    model.kind = ModelFileKind::Model;
    model.version = version;
    model.body.assign(body.begin(), body.end());
    return model;
}

// Version 0x0A: the body is the rest of the file, as it is.
[[nodiscard]] Result<ModelFile> OpenPlainModel(ByteReader& reader) {
    auto body = reader.ReadBytes(reader.Remaining(), "the body");
    if (!body) {
        return tl::unexpected(body.error());
    }
    return Model(kPlainModelVersion, *body);
}

// Version 0x0C: the size of the encrypted data, at least the header of the body and at most the bytes after
// it, and then the data, decrypted into the body. The reader refuses a size larger than the bytes that are
// left before any memory is reserved for the body.
[[nodiscard]] Result<ModelFile> OpenMapCipherModel(ByteReader& reader) {
    auto size = reader.Read<std::int32_t>("the size of the encrypted data");
    if (!size) {
        return tl::unexpected(size.error());
    }
    if (*size < static_cast<std::int32_t>(kModelBodyHeaderSize)) {
        return MakeError("the size of the encrypted data is " + std::to_string(*size) +
                         ", smaller than the " + std::to_string(kModelBodyHeaderSize) +
                         " bytes of the header of the body");
    }
    auto encrypted = reader.ReadBytes(static_cast<std::size_t>(*size), "the encrypted data");
    if (!encrypted) {
        return tl::unexpected(encrypted.error());
    }
    ModelFile model = Model(kMapCipherModelVersion, *encrypted);
    DecryptMapCipher(model.body);
    if (!reader.AtEnd()) {
        model.warnings.push_back("the file has " + std::to_string(reader.Remaining()) +
                                 " bytes after the encrypted data, from byte " +
                                 std::to_string(reader.Offset()) + ", which are not part of the body");
    }
    return model;
}

} // namespace

Result<ModelFile> OpenModelFile(std::span<const std::byte> file) {
    if (!StartsWithModelMark(file)) {
        return ModelFile{};
    }
    ByteReader reader(file);
    auto mark = reader.Skip(kModelMark.size(), "the mark");
    if (!mark) {
        return tl::unexpected(mark.error());
    }
    auto version = reader.Read<std::uint8_t>("the version");
    if (!version) {
        return tl::unexpected(version.error());
    }
    switch (*version) {
    case kPlainModelVersion:
        return OpenPlainModel(reader);
    case kMapCipherModelVersion:
        return OpenMapCipherModel(reader);
    case kTwoStageModelVersion:
        return MakeError(
            "the model has the version 0x0E, which exists in the original game but the Nexum does not "
            "read yet (ADR 0045)");
    default:
        return MakeError("the model has the unknown version " + VersionText(*version) +
                         ": the Nexum reads only the versions 0x0A and 0x0C");
    }
}

} // namespace muimport::formats
