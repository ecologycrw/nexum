#pragma once

// The start that the headers of the formats of the cache share (ADR 0044): the mark, the format version, the
// reserved field and the conversion version, in every format, and then, in a format that keeps the result of
// one source, the SHA-256 of that source. The fields after it are of each format. The texture is not one of
// them: it is a KTX2 file, whose header is another.

#include <array>
#include <cstddef>
#include <cstdint>
#include <tuple>

#include "Nexum/Assets/Origin.hpp"
#include "Nexum/Core/ByteReader.hpp"
#include "Nexum/Core/ByteWriter.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace nexum::assets {

// What tells a format apart from the others, at the start of its header.
struct CacheFormat {
    // The letters that name the format and the byte 1A, which stops a text reader that opens the file by
    // mistake.
    std::array<std::byte, 8> mark{};
    // The only version of the format that this Nexum writes and reads.
    std::uint16_t version = 0;
};

// The bytes of the start of a header, from the mark to the conversion version, and to the SHA-256.
inline constexpr std::size_t kHeaderStartSize = std::tuple_size_v<decltype(CacheFormat::mark)> + 2 + 2 + 4;
inline constexpr std::size_t kHeaderOriginSize =
    kHeaderStartSize + std::tuple_size_v<decltype(core::Sha256Digest::bytes)>;

// Reads the start of a header until the conversion version, which it gives. Refuses, with the reason and in
// this order: data without the whole mark of the format; another format version; a reserved field other than
// 0; and data cut in one of the fields.
[[nodiscard]] core::Result<std::uint32_t> ReadHeaderStart(core::ByteReader& reader,
                                                          const CacheFormat& format);

// Reads the start of a header until the SHA-256 of the source, with the refusals of ReadHeaderStart before
// the ones of the SHA-256.
[[nodiscard]] core::Result<Origin> ReadHeaderOrigin(core::ByteReader& reader, const CacheFormat& format);

// Write what the two functions above read.
void WriteHeaderStart(core::ByteWriter& writer, const CacheFormat& format, std::uint32_t conversionVersion);
void WriteHeaderOrigin(core::ByteWriter& writer, const CacheFormat& format, const Origin& origin);

} // namespace nexum::assets
