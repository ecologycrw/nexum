#pragma once

// Audio files of the tests (CA-09 of slice 7), written byte by byte from the public formats, as the plan of
// slice 7 writes them ("Os áudios no muimport"): the WAV, chunk by chunk; the frames of MPEG audio, header by
// header, and the ID3v2 tag; and the first page of an Ogg, with its table of segments and its first packet.
// Nothing is copied from a real file, and no size is taken from the readers: each one is written by the test,
// or comes from an account of its own in Python, from the norms alone (the commit of T19 of slice 7).

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string_view>
#include <vector>

namespace muimport::tests::audio {

using Bytes = std::vector<std::byte>;

inline void Append(Bytes& bytes, std::string_view text) {
    for (const char letter : text) {
        bytes.push_back(static_cast<std::byte>(letter));
    }
}

inline void AppendU16(Bytes& bytes, std::uint16_t value) {
    bytes.push_back(std::byte{static_cast<std::uint8_t>(value & 0xFFU)});
    bytes.push_back(std::byte{static_cast<std::uint8_t>(value >> 8U)});
}

inline void AppendU32(Bytes& bytes, std::uint32_t value) {
    AppendU16(bytes, static_cast<std::uint16_t>(value & 0xFFFFU));
    AppendU16(bytes, static_cast<std::uint16_t>(value >> 16U));
}

inline void AppendBytes(Bytes& bytes, std::span<const std::byte> more) {
    bytes.insert(bytes.end(), more.begin(), more.end());
}

[[nodiscard]] inline Bytes Text(std::string_view text) {
    Bytes bytes;
    Append(bytes, text);
    return bytes;
}

// The bytes 1, 2, 3…, going around after 255, of a part that the identification does not read.
[[nodiscard]] inline Bytes Samples(std::size_t count) {
    Bytes samples;
    for (std::size_t at = 0; at < count; ++at) {
        samples.push_back(std::byte{static_cast<std::uint8_t>((at + 1) & 0xFFU)});
    }
    return samples;
}

// The WAV.

using Guid = std::array<std::uint8_t, 16>;

// A chunk whose header says `size` bytes, with `body` after it, as it is: no byte completes an odd size.
[[nodiscard]] inline Bytes ChunkWithSize(std::string_view name, std::uint32_t size,
                                         std::span<const std::byte> body) {
    Bytes chunk;
    Append(chunk, name);
    AppendU32(chunk, size);
    AppendBytes(chunk, body);
    return chunk;
}

// A whole chunk: its name, its size, its bytes and, after an odd size, the byte 0 that completes it.
[[nodiscard]] inline Bytes Chunk(std::string_view name, const Bytes& body) {
    Bytes chunk = ChunkWithSize(name, static_cast<std::uint32_t>(body.size()), body);
    if (body.size() % 2 != 0) {
        chunk.push_back(std::byte{0});
    }
    return chunk;
}

// The 16 bytes of the fields of a chunk "fmt ": the format, the channels, the samples per second, the bytes
// per second, the alignment of a block and the bits per sample.
[[nodiscard]] inline Bytes FormatFields(std::uint16_t format, std::uint16_t channels,
                                        std::uint32_t sampleRate, std::uint16_t bitsPerSample) {
    const auto blockAlign = static_cast<std::uint16_t>(channels * ((bitsPerSample + 7U) / 8U));
    Bytes fields;
    AppendU16(fields, format);
    AppendU16(fields, channels);
    AppendU32(fields, sampleRate);
    AppendU32(fields, sampleRate * blockAlign);
    AppendU16(fields, blockAlign);
    AppendU16(fields, bitsPerSample);
    return fields;
}

// The 40 bytes of a chunk "fmt " of the format 0xFFFE: the fields, the size of the extension (22), the valid
// bits, the mask of the channels and the subformat.
[[nodiscard]] inline Bytes ExtensibleFields(std::uint16_t channels, std::uint32_t sampleRate,
                                            std::uint16_t bitsPerSample, const Guid& subformat) {
    Bytes fields = FormatFields(0xFFFE, channels, sampleRate, bitsPerSample);
    AppendU16(fields, 22);
    AppendU16(fields, bitsPerSample);
    AppendU32(fields, 3);
    AppendBytes(fields, std::as_bytes(std::span(subformat)));
    return fields;
}

[[nodiscard]] inline Bytes Pcm(std::uint16_t channels, std::uint32_t sampleRate,
                               std::uint16_t bitsPerSample) {
    return Chunk("fmt ", FormatFields(1, channels, sampleRate, bitsPerSample));
}

[[nodiscard]] inline Bytes Data(std::size_t count) {
    return Chunk("data", Samples(count));
}

// The header of the RIFF, with the size of what follows it, and the chunks.
[[nodiscard]] inline Bytes Wav(const std::vector<Bytes>& chunks) {
    Bytes body;
    Append(body, "WAVE");
    for (const Bytes& chunk : chunks) {
        AppendBytes(body, chunk);
    }
    Bytes file;
    Append(file, "RIFF");
    AppendU32(file, static_cast<std::uint32_t>(body.size()));
    AppendBytes(file, body);
    return file;
}

// The MP3.

// The fields of the header of a frame, as their bits.
struct MpegHeader {
    // 3 is MPEG-1, 2 is MPEG-2, 1 is not valid, and 0 is the MPEG 2.5, outside the norms.
    std::uint8_t version = 3;
    // 3 is the layer I, 2 the layer II, 1 the layer III, and 0 is not valid.
    std::uint8_t layer = 1;
    // The index of the bitrate: 0 is the free bitrate, and 15 is not valid.
    std::uint8_t bitrate = 9;
    // The index of the sample rate: 3 is not valid.
    std::uint8_t sampleRate = 0;
    std::uint8_t padding = 0;
    // 0 is stereo, 1 the joint stereo, 2 the dual channel and 3 mono.
    std::uint8_t mode = 0;
};

// MPEG-1, layer III, 128 kbit/s (the index 9), 44100 Hz (the index 0), stereo, without padding.
inline constexpr MpegHeader kMpeg1Layer3{
    .version = 3, .layer = 1, .bitrate = 9, .sampleRate = 0, .padding = 0, .mode = 0};

// The bytes of a frame of kMpeg1Layer3: 144 × 128,000 ÷ 44,100, rounded down.
inline constexpr std::size_t kMpeg1Layer3FrameSize = 417;

// The 4 bytes of a header: the 11 bits of the sync, the version, the layer, the bit 1 of a frame without a
// CRC, the bitrate, the sample rate, the padding, and the mode in the 2 highest bits of the last byte.
[[nodiscard]] inline Bytes HeaderBytes(const MpegHeader& header) {
    const auto second =
        static_cast<std::uint8_t>(0xE0U | ((header.version & 3U) << 3U) | ((header.layer & 3U) << 1U) | 1U);
    const auto third = static_cast<std::uint8_t>(
        ((header.bitrate & 0xFU) << 4U) | ((header.sampleRate & 3U) << 2U) | ((header.padding & 1U) << 1U));
    const auto fourth = static_cast<std::uint8_t>((header.mode & 3U) << 6U);
    return {std::byte{0xFF}, std::byte{second}, std::byte{third}, std::byte{fourth}};
}

// A frame of `size` bytes: its header and the bytes 1, 2, 3… of its audio, which have no sync, since 255 is
// followed by 0.
[[nodiscard]] inline Bytes MpegFrame(const MpegHeader& header, std::size_t size) {
    Bytes frame = HeaderBytes(header);
    AppendBytes(frame, Samples(size - frame.size()));
    return frame;
}

// The first frame, of `size` bytes, and a second one of the same header.
[[nodiscard]] inline Bytes TwoFrames(const MpegHeader& header, std::size_t size) {
    Bytes frames = MpegFrame(header, size);
    AppendBytes(frames, MpegFrame(header, size));
    return frames;
}

// The 7-bit bytes of the size of an ID3v2 tag, the highest first.
inline void AppendTagSize(Bytes& bytes, std::uint32_t size) {
    for (const unsigned shift : {21U, 14U, 7U, 0U}) {
        bytes.push_back(std::byte{static_cast<std::uint8_t>((size >> shift) & 0x7FU)});
    }
}

// An ID3v2 tag of the version 4.0: its header, `body`, and the footer of 10 bytes when `footer`.
[[nodiscard]] inline Bytes Id3Tag(const Bytes& body, bool footer) {
    const auto size = static_cast<std::uint32_t>(body.size());
    const std::byte flags{footer ? std::uint8_t{0x10} : std::uint8_t{0x00}};
    Bytes tag;
    Append(tag, "ID3");
    tag.push_back(std::byte{4});
    tag.push_back(std::byte{0});
    tag.push_back(flags);
    AppendTagSize(tag, size);
    AppendBytes(tag, body);
    if (footer) {
        Append(tag, "3DI");
        tag.push_back(std::byte{4});
        tag.push_back(std::byte{0});
        tag.push_back(flags);
        AppendTagSize(tag, size);
    }
    return tag;
}

// The Ogg.

// The flag of the first page of a stream.
inline constexpr std::uint8_t kStartOfStream = 0x02;

// A page: "OggS", its version and its flags, the fields that the identification does not read (the position,
// the serial number, the number of the page and the checksum, all 0), its table of segments and its body.
[[nodiscard]] inline Bytes OggPage(std::uint8_t version, std::uint8_t flags,
                                   const std::vector<std::uint8_t>& segments, const Bytes& body) {
    Bytes page;
    Append(page, "OggS");
    page.push_back(std::byte{version});
    page.push_back(std::byte{flags});
    page.resize(page.size() + 20);
    page.push_back(std::byte{static_cast<std::uint8_t>(segments.size())});
    for (const std::uint8_t segment : segments) {
        page.push_back(std::byte{segment});
    }
    AppendBytes(page, body);
    return page;
}

// The 30 bytes of the identification of a Vorbis: the type 1, "vorbis", the version, the channels, the
// samples per second, the three bitrates (all 0), the two sizes of a block (2^8 and 2^11) and the bit of the
// framing.
[[nodiscard]] inline Bytes VorbisIdentification(std::uint32_t version, std::uint8_t channels,
                                                std::uint32_t sampleRate) {
    Bytes packet{std::byte{1}};
    Append(packet, "vorbis");
    AppendU32(packet, version);
    packet.push_back(std::byte{channels});
    AppendU32(packet, sampleRate);
    packet.resize(packet.size() + 12);
    packet.push_back(std::byte{0xB8});
    packet.push_back(std::byte{1});
    return packet;
}

// The first page of an Ogg Vorbis: the start of the stream, and the identification alone, in one segment.
[[nodiscard]] inline Bytes OggVorbis(std::uint8_t channels, std::uint32_t sampleRate) {
    return OggPage(0, kStartOfStream, {30}, VorbisIdentification(0, channels, sampleRate));
}

} // namespace muimport::tests::audio
