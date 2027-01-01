#include "HeaderStart.hpp"

#include <algorithm>
#include <span>
#include <string>

namespace nexum::assets {

namespace {

using core::ByteReader;
using core::ByteWriter;
using core::MakeError;
using core::Result;

// The letters of the mark, without the byte 1A that ends it.
[[nodiscard]] std::string NameOf(const CacheFormat& format) {
    std::string name;
    for (const std::byte letter : std::span(format.mark).first(format.mark.size() - 1)) {
        name += static_cast<char>(letter);
    }
    return name;
}

} // namespace

Result<std::uint32_t> ReadHeaderStart(ByteReader& reader, const CacheFormat& format) {
    const auto mark = reader.ReadBytes(format.mark.size(), "the mark");
    if (!mark || !std::ranges::equal(*mark, format.mark)) {
        return MakeError("the data does not start with the mark " + NameOf(format));
    }
    const auto version = reader.Read<std::uint16_t>("the format version");
    if (!version) {
        return tl::unexpected(version.error());
    }
    if (*version != format.version) {
        return MakeError("the format version " + std::to_string(*version) +
                         " is unknown: this Nexum reads the version " + std::to_string(format.version));
    }
    const auto reserved = reader.Read<std::uint16_t>("the reserved field of the header");
    if (!reserved) {
        return tl::unexpected(reserved.error());
    }
    if (*reserved != 0) {
        return MakeError("the reserved field of the header is " + std::to_string(*reserved) + ", not 0");
    }
    return reader.Read<std::uint32_t>("the conversion version");
}

Result<Origin> ReadHeaderOrigin(ByteReader& reader, const CacheFormat& format) {
    const auto conversionVersion = ReadHeaderStart(reader, format);
    if (!conversionVersion) {
        return tl::unexpected(conversionVersion.error());
    }
    Origin origin{.conversionVersion = *conversionVersion, .source = {}};
    const auto source = reader.ReadBytes(origin.source.bytes.size(), "the SHA-256 of the source");
    if (!source) {
        return tl::unexpected(source.error());
    }
    std::ranges::copy(*source, origin.source.bytes.begin());
    return origin;
}

void WriteHeaderStart(ByteWriter& writer, const CacheFormat& format, std::uint32_t conversionVersion) {
    writer.WriteBytes(format.mark);
    writer.Write(format.version);
    writer.Write(std::uint16_t{0});
    writer.Write(conversionVersion);
}

void WriteHeaderOrigin(ByteWriter& writer, const CacheFormat& format, const Origin& origin) {
    WriteHeaderStart(writer, format, origin.conversionVersion);
    writer.WriteBytes(origin.source.bytes);
}

} // namespace nexum::assets
