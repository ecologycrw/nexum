// Fuzz target of the ground of the maps of the original game (World{N}/EncTerrain{N}.map)
// (cmake/NexumFuzzing.cmake), for CA-10 and CA-25 of slice 10: any bytes give the ground or a refusal with a
// reason, never a crash. The reading keeps its promises (GroundFile.hpp): it accepts exactly the files with
// the right size and the map number of their folder, gives every byte of the three layers as the file has it,
// and its warnings say how many cells have a number of no texture and which is the first.
//
// The reading refuses every size but one before anything else, and few of the bytes that the fuzzer makes
// have it. So an input of another size is refused, and then it is spread over the contents of a whole file,
// which is encrypted and read. The seeds of this second reading have only a few bytes.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "MuImport/Formats/Crypto/MapCipher.hpp"
#include "MuImport/Formats/Ground/GroundFile.hpp"

namespace {

using Bytes = std::vector<std::byte>;
using muimport::formats::ReadGroundFile;

constexpr std::size_t kSize = 196'610;
constexpr std::size_t kCells = 65'536;

// A broken promise stops the program, which libFuzzer and the test of the seeds report as a failure.
void Require(bool promise) {
    if (!promise) {
        std::abort();
    }
}

// The number at `at` of the plain contents of a file.
[[nodiscard]] std::uint8_t NumberAt(const Bytes& plain, std::size_t at) {
    return std::to_integer<std::uint8_t>(plain[at]);
}

void RequireRefused(std::span<const std::byte> file, std::uint32_t folder, const std::string& reason) {
    const auto read = ReadGroundFile(file, folder);
    Require(!read.has_value() && read.error().message == reason);
}

// Every value of a layer is the byte of the file, from `start` on.
void RequireLayer(const std::vector<std::uint8_t>& layer, const Bytes& plain, std::size_t start) {
    Require(std::ranges::equal(std::as_bytes(std::span(layer)), std::span(plain).subspan(start, kCells)));
}

// The warning of the numbers of no texture in the layer from `start` on, written apart from the reader:
// nothing without one of them. `none` is the number that means no texture, in the only layer that has it.
[[nodiscard]] std::optional<std::string> ExpectedWarning(const Bytes& plain, std::size_t start,
                                                         const std::string& name,
                                                         std::optional<std::uint8_t> none) {
    std::size_t bad = 0;
    std::size_t first = 0;
    for (std::size_t cell = kCells; cell-- > 0;) {
        const std::uint8_t number = NumberAt(plain, start + cell);
        if (number >= 30 && number != none) {
            ++bad;
            first = cell;
        }
    }
    if (bad == 0) {
        return std::nullopt;
    }
    return "the " + name + " layer has " + std::to_string(bad) + (bad == 1 ? " cell" : " cells") +
           " with a number that is not a texture (0 to 29)" + (none ? " or none (255)" : "") +
           ": the first is (" + std::to_string(first % 256) + ", " + std::to_string(first / 256) +
           "), with " + std::to_string(NumberAt(plain, start + first));
}

// The reading of a file whose plain contents are `plain`, in its own folder and in another: the next one, or
// one whose number has the same lowest byte, as the version of the file says.
void RequireReading(std::span<const std::byte> file, const Bytes& plain) {
    const std::uint32_t mapNumber = NumberAt(plain, 1);
    const std::uint32_t other = mapNumber + (NumberAt(plain, 0) % 2 == 0 ? 256 : 1);
    RequireRefused(file, other,
                   "the header gives the map number " + std::to_string(mapNumber) +
                       ", and the folder gives " + std::to_string(other) +
                       ": the original game closes on this file");
    const auto read = ReadGroundFile(file, mapNumber);
    Require(read.has_value());
    RequireLayer(read->lower, plain, 2);
    RequireLayer(read->upper, plain, 65'538);
    RequireLayer(read->blend, plain, 131'074);

    std::vector<std::string> warnings;
    if (const std::uint8_t version = NumberAt(plain, 0); version != 0) {
        warnings.push_back("byte 0 of the header, the version, is " + std::to_string(version) +
                           ", and a ground file has 0: the original game ignores it");
    }
    if (const auto lower = ExpectedWarning(plain, 2, "lower", std::nullopt); lower) {
        warnings.push_back(*lower);
    }
    if (const auto upper = ExpectedWarning(plain, 65'538, "upper", std::uint8_t{255}); upper) {
        warnings.push_back(*upper);
    }
    Require(read->warnings == warnings);
}

// The plain contents of a whole file: the first two bytes of the input are the header, and the others go
// again and again over the three layers. The input has at least three bytes.
[[nodiscard]] Bytes Spread(std::span<const std::byte> input) {
    Bytes plain(kSize);
    std::ranges::copy(input.first(2), plain.begin());
    const auto values = input.subspan(2);
    for (std::size_t at = 2; at < kSize; at += values.size()) {
        std::ranges::copy(values.first(std::min(values.size(), kSize - at)),
                          plain.begin() + static_cast<std::ptrdiff_t>(at));
    }
    return plain;
}

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const auto input = std::as_bytes(std::span<const std::uint8_t>(data, size));
    if (size == kSize) {
        Bytes plain(input.begin(), input.end());
        muimport::formats::DecryptMapCipher(plain);
        RequireReading(input, plain);
        return 0;
    }
    RequireRefused(input, 1,
                   "the file has " + std::to_string(size) + (size == 1 ? " byte" : " bytes") +
                       ", and a ground file has 196610");
    if (size > 2) {
        const Bytes plain = Spread(input);
        Bytes file = plain;
        muimport::formats::EncryptMapCipher(file);
        RequireReading(file, plain);
    }
    return 0;
}
