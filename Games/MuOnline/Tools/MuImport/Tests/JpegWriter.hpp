#pragma once

// Writes small JPEG files for the tests, by hand and without a library, from the norm of the JPEG (ITU-T
// T.81): the markers, the tables and the coded data of each block. The tests may not use libjpeg-turbo, which
// only Private/Formats/Texture/ may include (INV-10), and a writer of their own also makes the files the
// decoder is not meant to accept.
//
// The tables are the same in every file: one table of quantization with a single value in its 64 entries;
// one Huffman table for the averages (DC), with the 12 categories in codes of 4 bits; and one for the other
// coefficients (AC), with the 176 symbols of a run of 0 to 15 zeros and a size of 0 to 10 in codes of 8 bits.
// They are not efficient, only valid.

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <vector>

namespace muimport::tests {

using JpegBytes = std::vector<std::byte>;

// The 64 quantized coefficients of a block of 8 × 8 samples, in the natural order: row by row of frequencies,
// the first one the average (DC). With the quantization 8, a block whose only coefficient is the average L
// gives the sample 128 + L in all its 64 places.
using JpegBlock = std::array<int, 64>;

[[nodiscard]] inline JpegBlock LevelBlock(int level) {
    JpegBlock block{};
    block[0] = level;
    return block;
}

struct JpegComponent {
    std::uint8_t id = 1;
    std::uint8_t horizontal = 1;
    std::uint8_t vertical = 1;
};

namespace jpeg {

// The codes of the markers.
inline constexpr std::uint8_t kStartOfImage = 0xD8;
inline constexpr std::uint8_t kEndOfImage = 0xD9;
inline constexpr std::uint8_t kBaselineFrame = 0xC0;
inline constexpr std::uint8_t kProgressiveFrame = 0xC2;
inline constexpr std::uint8_t kHuffmanTables = 0xC4;
inline constexpr std::uint8_t kQuantizationTable = 0xDB;
inline constexpr std::uint8_t kStartOfScan = 0xDA;
inline constexpr std::uint8_t kAdobe = 0xEE;

// The place in the natural order of each coefficient in the order of the file, the zigzag.
inline constexpr std::array<std::size_t, 64> kZigzag{
    0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,  12, 19, 26, 33, 40, 48,
    41, 34, 27, 20, 13, 6,  7,  14, 21, 28, 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23,
    30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};

inline constexpr int kDcCategories = 12;
inline constexpr int kDcCodeBits = 4;
inline constexpr int kAcRuns = 16;
inline constexpr int kAcSizes = 11;
inline constexpr int kAcCodeBits = 8;
// A run of 16 zeros, and the end of the block.
inline constexpr std::uint8_t kSixteenZeros = 0xF0;
inline constexpr std::uint8_t kEndOfBlock = 0x00;
// The longest run of blocks without coefficients that one code of a progressive scan gives.
inline constexpr std::uint32_t kLongestEndOfBlockRun = 32767;

// The symbols of the AC table, in the order of their codes: first the runs with size 0, then each run with
// the sizes from 1 to 10.
[[nodiscard]] inline std::vector<std::uint8_t> AcSymbols() {
    std::vector<std::uint8_t> symbols;
    for (int run = 0; run < kAcRuns; ++run) {
        symbols.push_back(static_cast<std::uint8_t>(run << 4));
    }
    for (int run = 0; run < kAcRuns; ++run) {
        for (int size = 1; size < kAcSizes; ++size) {
            symbols.push_back(static_cast<std::uint8_t>((run << 4) | size));
        }
    }
    return symbols;
}

[[nodiscard]] inline std::uint32_t AcCode(std::uint8_t symbol) {
    const int run = symbol >> 4;
    const int size = symbol & 0x0F;
    return size == 0 ? static_cast<std::uint32_t>(run)
                     : static_cast<std::uint32_t>(kAcRuns + (run * (kAcSizes - 1)) + size - 1);
}

// The category of a value: how many bits its size needs.
[[nodiscard]] inline int CategoryOf(int value) {
    return static_cast<int>(std::bit_width(static_cast<unsigned>(value < 0 ? -value : value)));
}

// The bits that follow the category: the value, or the value minus 1 when it is negative.
[[nodiscard]] inline std::uint32_t ExtraBitsOf(int value, int category) {
    return static_cast<std::uint32_t>(value >= 0 ? value : value + (1 << category) - 1);
}

} // namespace jpeg

class JpegWriter {
public:
    // A marker without data, such as the start and the end of the image.
    void Marker(std::uint8_t code) {
        FlushBits();
        Byte(0xFF);
        Byte(code);
    }

    // A marker with its length and its data.
    void Segment(std::uint8_t code, const std::vector<std::uint8_t>& data) {
        Marker(code);
        Word(static_cast<std::uint16_t>(data.size() + 2));
        for (const std::uint8_t value : data) {
            Byte(value);
        }
    }

    // Bytes as they are, outside the coded data.
    void Raw(std::initializer_list<std::uint8_t> values) {
        FlushBits();
        for (const std::uint8_t value : values) {
            Byte(value);
        }
    }

    void Quantization(std::uint8_t value) {
        std::vector<std::uint8_t> data{0x00};
        data.insert(data.end(), 64, value);
        Segment(jpeg::kQuantizationTable, data);
    }

    // The DC table 0 and the AC table 0.
    void HuffmanTables() {
        std::vector<std::uint8_t> data{0x00};
        AppendCounts(data, jpeg::kDcCodeBits, jpeg::kDcCategories);
        for (int category = 0; category < jpeg::kDcCategories; ++category) {
            data.push_back(static_cast<std::uint8_t>(category));
        }
        const std::vector<std::uint8_t> acSymbols = jpeg::AcSymbols();
        data.push_back(0x10);
        AppendCounts(data, jpeg::kAcCodeBits, static_cast<int>(acSymbols.size()));
        data.insert(data.end(), acSymbols.begin(), acSymbols.end());
        Segment(jpeg::kHuffmanTables, data);
    }

    // The marker of Adobe, which names the colors of a JPEG of 4 components: transform 0 for CMYK and 2 for
    // YCCK.
    void Adobe(std::uint8_t transform) {
        Segment(jpeg::kAdobe, {'A', 'd', 'o', 'b', 'e', 0x00, 0x64, 0x00, 0x00, 0x00, 0x00, transform});
    }

    void Frame(std::uint8_t code, std::uint16_t width, std::uint16_t height,
               const std::vector<JpegComponent>& components, std::uint8_t precision = 8) {
        std::vector<std::uint8_t> data{precision,   High(height),
                                       Low(height), High(width),
                                       Low(width),  static_cast<std::uint8_t>(components.size())};
        for (const JpegComponent& component : components) {
            data.push_back(component.id);
            data.push_back(static_cast<std::uint8_t>((component.horizontal << 4) | component.vertical));
            data.push_back(0x00);
        }
        Segment(code, data);
    }

    // The header of a scan of the components given, all with the tables given (DC in the high half, AC in the
    // low one), from the coefficient `first` to `last`, with the bit positions of the successive
    // approximation.
    void Scan(const std::vector<std::uint8_t>& componentIds, std::uint8_t first = 0, std::uint8_t last = 63,
              std::uint8_t previousBit = 0, std::uint8_t bit = 0, std::uint8_t tables = 0x00) {
        std::vector<std::uint8_t> data{static_cast<std::uint8_t>(componentIds.size())};
        for (const std::uint8_t id : componentIds) {
            data.push_back(id);
            data.push_back(tables);
        }
        data.push_back(first);
        data.push_back(last);
        data.push_back(static_cast<std::uint8_t>((previousBit << 4) | bit));
        Segment(jpeg::kStartOfScan, data);
    }

    // The coded difference of an average to the previous one of the same component.
    void Average(int difference) {
        const int category = jpeg::CategoryOf(difference);
        Bits(static_cast<std::uint32_t>(category), jpeg::kDcCodeBits);
        Bits(jpeg::ExtraBitsOf(difference, category), category);
    }

    // The other 63 coefficients of a block, in the zigzag order, as a sequential scan codes them.
    void Coefficients(const JpegBlock& block) {
        int run = 0;
        for (std::size_t index = 1; index < block.size(); ++index) {
            const int value = block[jpeg::kZigzag[index]];
            if (value == 0) {
                ++run;
                continue;
            }
            for (; run >= jpeg::kAcRuns; run -= jpeg::kAcRuns) {
                Symbol(jpeg::kSixteenZeros);
            }
            const int category = jpeg::CategoryOf(value);
            Symbol(static_cast<std::uint8_t>((run << 4) | category));
            Bits(jpeg::ExtraBitsOf(value, category), category);
            run = 0;
        }
        if (run > 0) {
            Symbol(jpeg::kEndOfBlock);
        }
    }

    // In a scan of a progressive JPEG, the end of `count` blocks with no coefficient in the band.
    void EmptyBlocks(std::uint32_t count) {
        while (count > 0) {
            const std::uint32_t run =
                count < jpeg::kLongestEndOfBlockRun ? count : jpeg::kLongestEndOfBlockRun;
            const int extra = static_cast<int>(std::bit_width(run)) - 1;
            Symbol(static_cast<std::uint8_t>(extra << 4));
            Bits(run - (1U << static_cast<unsigned>(extra)), extra);
            count -= run;
        }
    }

    [[nodiscard]] JpegBytes Bytes() {
        FlushBits();
        return m_bytes;
    }

private:
    [[nodiscard]] static std::uint8_t High(std::uint16_t value) {
        return static_cast<std::uint8_t>(value >> 8U);
    }

    [[nodiscard]] static std::uint8_t Low(std::uint16_t value) {
        return static_cast<std::uint8_t>(value & 0xFFU);
    }

    static void AppendCounts(std::vector<std::uint8_t>& data, int codeBits, int count) {
        for (int bits = 1; bits <= 16; ++bits) {
            data.push_back(static_cast<std::uint8_t>(bits == codeBits ? count : 0));
        }
    }

    void Byte(std::uint8_t value) { m_bytes.push_back(std::byte{value}); }

    void Word(std::uint16_t value) {
        Byte(High(value));
        Byte(Low(value));
    }

    void Symbol(std::uint8_t symbol) { Bits(jpeg::AcCode(symbol), jpeg::kAcCodeBits); }

    // The bits of the coded data, the highest first. A byte FF in it is followed by a 00.
    void Bits(std::uint32_t value, int count) {
        for (int bit = count - 1; bit >= 0; --bit) {
            m_bitBuffer = (m_bitBuffer << 1U) | ((value >> static_cast<unsigned>(bit)) & 1U);
            if (++m_bitCount == 8) {
                CodedByte(static_cast<std::uint8_t>(m_bitBuffer));
                m_bitBuffer = 0;
                m_bitCount = 0;
            }
        }
    }

    void CodedByte(std::uint8_t value) {
        Byte(value);
        if (value == 0xFF) {
            Byte(0x00);
        }
    }

    // The last byte of the coded data is completed with ones.
    void FlushBits() {
        if (m_bitCount > 0) {
            const int missing = 8 - m_bitCount;
            CodedByte(static_cast<std::uint8_t>((m_bitBuffer << static_cast<unsigned>(missing)) |
                                                ((1U << static_cast<unsigned>(missing)) - 1U)));
            m_bitBuffer = 0;
            m_bitCount = 0;
        }
    }

    JpegBytes m_bytes;
    // The bits of the byte being written, fewer than 8.
    std::uint32_t m_bitBuffer = 0;
    int m_bitCount = 0;
};

// The colors of a whole JPEG and the components that give them.
enum class JpegColors : std::uint8_t {
    // 1 component.
    Gray,
    // 3 components, numbered 1, 2 and 3.
    YCbCr,
    // 4 components and the marker of Adobe with the transform 0.
    Cmyk,
    // 4 components and the marker of Adobe with the transform 2.
    Ycck,
};

struct JpegImage {
    std::uint16_t width = 8;
    std::uint16_t height = 8;
    JpegColors colors = JpegColors::YCbCr;
    // The sampling of the first component. The others use 1 × 1, so with 2 × 1 the colors have half the
    // width of the image.
    std::uint8_t firstHorizontal = 1;
    std::uint8_t firstVertical = 1;
    std::uint8_t quantization = 8;
};

[[nodiscard]] inline std::vector<JpegComponent> ComponentsOf(const JpegImage& image) {
    std::size_t count = 3;
    if (image.colors == JpegColors::Gray) {
        count = 1;
    } else if (image.colors == JpegColors::Cmyk || image.colors == JpegColors::Ycck) {
        count = 4;
    }
    std::vector<JpegComponent> components;
    for (std::size_t index = 0; index < count; ++index) {
        components.push_back(JpegComponent{.id = static_cast<std::uint8_t>(index + 1)});
    }
    components.front().horizontal = image.firstHorizontal;
    components.front().vertical = image.firstVertical;
    return components;
}

[[nodiscard]] inline std::vector<std::uint8_t> IdsOf(const std::vector<JpegComponent>& components) {
    std::vector<std::uint8_t> ids;
    for (const JpegComponent& component : components) {
        ids.push_back(component.id);
    }
    return ids;
}

// The start of every file: the image, the marker of Adobe for 4 components, the tables and the frame.
inline void WriteJpegStart(JpegWriter& writer, const JpegImage& image, std::uint8_t frame) {
    writer.Marker(jpeg::kStartOfImage);
    if (image.colors == JpegColors::Cmyk) {
        writer.Adobe(0);
    } else if (image.colors == JpegColors::Ycck) {
        writer.Adobe(2);
    }
    writer.Quantization(image.quantization);
    writer.HuffmanTables();
    writer.Frame(frame, image.width, image.height, ComponentsOf(image));
}

// The blocks of a scan of all the components, as the MCUs order them: row by row of MCUs, and in each one the
// blocks of each component, row by row. `blockAt(component, column, row)` gives each block, counted in the
// blocks of that component.
template <typename BlockAt>
void WriteInterleavedBlocks(JpegWriter& writer, const JpegImage& image, BlockAt blockAt, bool averagesOnly) {
    const std::vector<JpegComponent> components = ComponentsOf(image);
    const unsigned mcuWidth = 8U * image.firstHorizontal;
    const unsigned mcuHeight = 8U * image.firstVertical;
    const unsigned mcuColumns = (image.width + mcuWidth - 1U) / mcuWidth;
    const unsigned mcuRows = (image.height + mcuHeight - 1U) / mcuHeight;
    std::vector<int> previous(components.size(), 0);
    for (unsigned mcuRow = 0; mcuRow < mcuRows; ++mcuRow) {
        for (unsigned mcuColumn = 0; mcuColumn < mcuColumns; ++mcuColumn) {
            for (std::size_t index = 0; index < components.size(); ++index) {
                const JpegComponent& component = components[index];
                for (unsigned row = 0; row < component.vertical; ++row) {
                    for (unsigned column = 0; column < component.horizontal; ++column) {
                        const JpegBlock block = blockAt(index, (mcuColumn * component.horizontal) + column,
                                                        (mcuRow * component.vertical) + row);
                        writer.Average(block[0] - previous[index]);
                        previous[index] = block[0];
                        if (!averagesOnly) {
                            writer.Coefficients(block);
                        }
                    }
                }
            }
        }
    }
}

// A sequential JPEG with a single scan of all the components.
template <typename BlockAt>
[[nodiscard]] JpegBytes BaselineJpeg(const JpegImage& image, BlockAt blockAt) {
    JpegWriter writer;
    WriteJpegStart(writer, image, jpeg::kBaselineFrame);
    writer.Scan(IdsOf(ComponentsOf(image)));
    WriteInterleavedBlocks(writer, image, blockAt, false);
    writer.Marker(jpeg::kEndOfImage);
    return writer.Bytes();
}

// A sequential JPEG whose blocks all have the average `level` and no other coefficient.
[[nodiscard]] inline JpegBytes FlatJpeg(const JpegImage& image, int level = 0) {
    return BaselineJpeg(image, [level](std::size_t, unsigned, unsigned) { return LevelBlock(level); });
}

// A progressive JPEG of `scanCount` scans whose blocks have only the averages that `levelAt` gives. The first
// scan has the averages of all the components. Each of the others has one band of a single coefficient of one
// component, with no coefficient in any block, as a valid progression allows: the first scan of each band
// gives the bit 13, and the next 13 refine it down to the bit 0. Every component samples 1 × 1.
template <typename LevelAt>
[[nodiscard]] JpegBytes ProgressiveJpeg(const JpegImage& image, std::uint32_t scanCount, LevelAt levelAt) {
    JpegWriter writer;
    WriteJpegStart(writer, image, jpeg::kProgressiveFrame);
    const std::vector<JpegComponent> components = ComponentsOf(image);
    writer.Scan(IdsOf(components), 0, 0);
    WriteInterleavedBlocks(
        writer, image,
        [&levelAt](std::size_t component, unsigned column, unsigned row) {
            return LevelBlock(levelAt(component, column, row));
        },
        true);

    constexpr std::uint8_t kFirstBit = 13;
    const std::uint32_t blockCount = ((image.width + 7U) / 8U) * ((image.height + 7U) / 8U);
    std::uint32_t written = 1;
    for (std::uint8_t band = 1; band < 64 && written < scanCount; ++band) {
        for (const JpegComponent& component : components) {
            for (int bit = kFirstBit; bit >= 0 && written < scanCount; --bit) {
                const auto previousBit = static_cast<std::uint8_t>(bit == kFirstBit ? 0 : bit + 1);
                writer.Scan({component.id}, band, band, previousBit, static_cast<std::uint8_t>(bit));
                writer.EmptyBlocks(blockCount);
                ++written;
            }
        }
    }
    writer.Marker(jpeg::kEndOfImage);
    return writer.Bytes();
}

} // namespace muimport::tests
