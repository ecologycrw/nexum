// The real files of the game against the knowledge center (CA-11 of slice 7, CA-19 of slice 8 for the
// attributes of the maps, and CA-12 of slice 10 for their ground). The test runs only on the computer of the
// developer, with the data folder of an installation of the game, which NEXUM_REAL_DATA names. Without the
// variable, as in the verify and in the CI, each test writes that it is skipped, and CTest reports the
// program as skipped, never as passed (SKIP_REGULAR_EXPRESSION in CMakeLists.txt). The folder is only read,
// by the check and, for the ground, by the import of the importer, and no text file in it is opened. Only the
// numbers that the knowledge center measured are here: nothing of the files of the game, nor the path of the
// folder, is in the repository (INV-17), and no message of a failure shows that path.
//
// What is compared, with the numbers of the copy that the knowledge center analyzed (the plans of the slices
// 7, 8 and 10, "Fontes da central usadas"), written here apart from the readers:
// - the heights: the spec of the heights ("Medições nos arquivos reais") and its finding ("Medições nos 48
//   arquivos"): the 48 files, the size of each mode, the grids of World11 and of World19, and their headers;
//   the four grids with one height, World73 and World74 too, are the ones of "Grades com um valor só";
// - the attributes of the maps: their finding ("O que os dados reais mostram" and "Sentinelas"), measured
//   again on 2026-12-24 with only the files that the importer opens, World{N}/EncTerrain{M}.att without
//   case: the 59 files by their names, the bytes of each cell, the cells with a high byte, the map number in
//   the header, the 5 control cells, the mark of a character in each file and the largest attribute;
// - the ground of the maps: the spec of the ground (docs/specs/formatos/chao-do-mapa-map.md, "Visão geral"
//   and sections 2, 3, 11.2 and 11.4): the 49 files that the game opens and the 14 that it does not, the
//   texture numbers of every map and, of Lorencia, the SHA-256 of the file, the cells of each texture, the
//   cells of each kind of mix, five cells and the values of the blend;
// - the data tables: the finding of the tables (2.1 and 2.2, 4.1 and 4.2): each of the 96 .bmd and the .cws
//   with a profile, with its size, its quantities, its checksum and its SHA-256, where the finding gives
//   them; and the files without a profile. The spec of the models counts 156 .bmd that are not models: the 96
//   and 60 more;
// - the audio files: the spec of the sounds ("Os áudios analisados" and "Vetores dos áudios"): the 911
//   effects and the 47 songs, by kind, channels and sample rate, and the hash of each folder.
//
// The models and the textures are not converted here: the CA-15 of slice 3 has their numbers, and the import
// of the same folder shows them (CA-12 of slice 7). Only the ground is also imported, twice, into a cache in
// the build folder, which the test removes.
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "InstallationFolder.hpp"
#include "MuImport/App/AudioFolders.hpp"
#include "MuImport/App/CacheNames.hpp"
#include "MuImport/App/Installation.hpp"
#include "MuImport/App/InstallationCheck.hpp"
#include "MuImport/App/InstallationImport.hpp"
#include "MuImport/Convert/AttributeConversion.hpp"
#include "MuImport/Convert/ConversionVersion.hpp"
#include "MuImport/Convert/FileConversion.hpp"
#include "MuImport/Convert/GroundConversion.hpp"
#include "MuImport/Formats/Audio/AudioIdentity.hpp"
#include "MuImport/Formats/Height/HeightFile.hpp"
#include "MuImport/Formats/Table/TableCheck.hpp"
#include "MuImport/Output/CacheFolder.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Assets/CellField.hpp"
#include "Nexum/Assets/HeightField.hpp"
#include "Nexum/Assets/TileField.hpp"
#include "Nexum/Core/Sha256.hpp"
#include "Nexum/Platform/EnvironmentPath.hpp"

namespace {

namespace app = muimport::app;
namespace convert = muimport::convert;
namespace formats = muimport::formats;

using convert::SourceKind;
using formats::AudioKind;
using formats::HeightMode;
using formats::TableCheck;
using nexum::assets::CacheEntry;
using nexum::assets::CacheOutcome;
using nexum::assets::CacheResultKind;

// The variable that names the data folder of the real files.
constexpr const char* kRealDataVariable = "NEXUM_REAL_DATA";

// The paths of the installation change their case from one copy to the next, so they are compared in small
// ASCII letters.
[[nodiscard]] std::string InSmallLetters(std::string_view path) {
    std::string small(path);
    for (char& letter : small) {
        if (letter >= 'A' && letter <= 'Z') {
            letter = static_cast<char>(letter - 'A' + 'a');
        }
    }
    return small;
}

// A number that may be missing, as a failure shows it.
[[nodiscard]] std::string TextOf(std::optional<std::uint64_t> number) {
    return number ? std::to_string(*number) : "none";
}

// The value of a count of an entry, and nothing when the entry does not have it.
[[nodiscard]] std::optional<std::uint64_t> CountOf(const CacheEntry& entry, std::string_view name) {
    const auto found = std::ranges::find(entry.counts, name, &nexum::assets::CacheCount::name);
    return found == entry.counts.end() ? std::nullopt : std::optional<std::uint64_t>(found->value);
}

// ---------------------------------------------------------------------------------------------------------
// The real files, checked once for all the tests.

struct RealData {
    // The variable names a folder.
    bool named = false;
    // Why the folder could not be checked; empty when it was.
    std::string failure;
    std::filesystem::path folder;
    // The heights, the attributes and the ground of the maps, the data tables, every other .bmd and .cws that
    // is not a model, and the audio files, as the importer checks them.
    app::InstallationCheck check;
    // The files of the ground of the maps, as the listing of the installation gives them.
    app::InstallationListing grounds;
    // The .map that the importer does not open, in small letters and in the order of their bytes.
    std::vector<std::string> closedMaps;
};

// The start of a model, "BMD": a .bmd without it is another content (the spec of the models, "Começo do
// arquivo").
[[nodiscard]] bool StartsAsModel(const std::filesystem::path& file) {
    std::array<char, 3> start{};
    std::ifstream stream(file, std::ios::binary);
    stream.read(start.data(), static_cast<std::streamsize>(start.size()));
    return stream.gcount() == static_cast<std::streamsize>(start.size()) &&
           std::string_view(start.data(), start.size()) == "BMD";
}

// Whether the test checks the file at `path`: not a texture nor a model, whose conversion takes minutes, and
// not a file that the importer does not open.
[[nodiscard]] bool IsChecked(const std::filesystem::path& folder, std::string_view path) {
    const std::optional<SourceKind> kind = app::SourceKindOf(path);
    if (!kind || *kind == SourceKind::JpegTexture || *kind == SourceKind::TgaTexture) {
        return false;
    }
    return *kind != SourceKind::Model || !StartsAsModel(app::InstallationPath(folder, path));
}

// Keeps the files of the ground and the .map that the importer leaves closed, from the whole listing.
void KeepMaps(RealData& data, const app::InstallationListing& listing) {
    for (const app::InstallationFile& file : listing.files) {
        if (app::ExtensionOf(file.path) != "map") {
            continue;
        }
        if (app::SourceKindOf(file.path)) {
            data.grounds.files.push_back(file);
        } else {
            data.closedMaps.push_back(InSmallLetters(file.path));
        }
    }
    std::ranges::sort(data.closedMaps);
}

[[nodiscard]] RealData CheckRealData() {
    RealData data;
    const std::optional<std::filesystem::path> folder = nexum::platform::EnvironmentPath(kRealDataVariable);
    if (!folder) {
        return data;
    }
    data.named = true;
    data.folder = *folder;
    auto listing = app::ListInstallation(data.folder);
    if (!listing) {
        data.failure = std::string("could not list the folder that ") + kRealDataVariable +
                       " names: " + listing.error().message;
        return data;
    }
    KeepMaps(data, *listing);
    std::erase_if(listing->files,
                  [&data](const app::InstallationFile& file) { return !IsChecked(data.folder, file.path); });
    auto check = app::CheckInstallation(data.folder, *listing);
    if (!check) {
        data.failure = std::string("could not check the folder that ") + kRealDataVariable +
                       " names: " + check.error().message;
        return data;
    }
    data.check = std::move(*check);
    return data;
}

// The real files, or nothing, after writing that the test is skipped, when NEXUM_REAL_DATA names no folder. A
// folder that cannot be checked fails the test.
[[nodiscard]] const RealData* RealDataOrSkip() {
    static const RealData data = CheckRealData();
    if (!data.named) {
        std::fputs("skipped: NEXUM_REAL_DATA does not name the data folder of an installation of the game\n",
                   stdout);
        return nullptr;
    }
    REQUIRE_MESSAGE(data.failure.empty(), data.failure);
    return &data;
}

// The bytes of the whole file of an entry, read again from the installation.
[[nodiscard]] std::vector<char> SourceBytesOf(const RealData& data, const CacheEntry& entry) {
    auto bytes =
        app::ReadSourceFile(app::InstallationPath(data.folder, entry.source), app::kLargestSourceFile);
    REQUIRE_MESSAGE(bytes.has_value(), entry.source, ": ", (bytes ? std::string() : bytes.error().message));
    return std::move(*bytes);
}

// ---------------------------------------------------------------------------------------------------------
// The heights.

constexpr std::size_t kHeightFiles = 48;
constexpr std::uint64_t kEightBitSize = 66'620;
constexpr std::uint64_t kTwentyFourBitSize = 196'666;

// The mode of an entry of the heights of a map, and nothing for another file.
[[nodiscard]] std::optional<HeightMode> HeightModeOfEntry(const CacheEntry& entry) {
    const std::optional<SourceKind> kind = app::SourceKindOf(entry.source);
    return kind ? convert::HeightModeOf(*kind) : std::nullopt;
}

// The height grid that the importer makes of a height file of the installation, read back from its bytes.
[[nodiscard]] nexum::assets::HeightField GridOf(const RealData& data, const CacheEntry& entry) {
    const std::vector<char> bytes = SourceBytesOf(data, entry);
    const auto file = std::as_bytes(std::span<const char>(bytes));
    const convert::ConvertedFile converted =
        convert::ConvertFile(*app::SourceKindOf(entry.source), file, nexum::core::Sha256Of(file));
    auto grid = nexum::assets::ParseHeightField(converted.result);
    REQUIRE_MESSAGE(grid.has_value(), entry.source, ": ", (grid ? std::string() : grid.error().message));
    return std::move(*grid);
}

TEST_CASE("[0007-CA-11] the 48 real height files are converted, 45 of 8 bits and 3 of 24, with the 6 "
          "warnings of World11, World19, World73 and World74") {
    const RealData* data = RealDataOrSkip();
    if (data == nullptr) {
        return;
    }
    std::size_t files = 0;
    std::vector<std::string> timesThree;
    std::vector<std::string> twentyFourBits;
    std::vector<std::string> warnings;
    for (const CacheEntry& entry : data->check.entries) {
        const std::optional<HeightMode> mode = HeightModeOfEntry(entry);
        if (!mode) {
            continue;
        }
        CAPTURE(entry.source);
        ++files;
        const std::string path = InSmallLetters(entry.source);
        CHECK(entry.outcome == CacheOutcome::Converted);
        CHECK(entry.resultKind == CacheResultKind::HeightField);
        CHECK(entry.sourceSize == (*mode == HeightMode::TwentyFourBits ? kTwentyFourBitSize : kEightBitSize));
        if (*mode == HeightMode::TwentyFourBits) {
            twentyFourBits.push_back(path);
        }
        if (*mode == HeightMode::EightBitsTimesThree) {
            timesThree.push_back(path);
        }
        for (const std::string& message : entry.messages) {
            warnings.push_back(path + ": " + message);
        }
    }
    CHECK(files == kHeightFiles);
    // The listing gives the paths in the order of their bytes, with their case.
    std::ranges::sort(twentyFourBits);
    std::ranges::sort(warnings);
    CHECK(twentyFourBits == std::vector<std::string>{"world43/terrainheight.ozb", "world64/terrainheight.ozb",
                                                     "world67/terrainheight.ozb"});
    CHECK(timesThree == std::vector<std::string>{"world56/terrainheight.ozb"});
    // The header of World11 says 24 bits, and World19 has only zeros, without a header.
    CHECK(warnings ==
          std::vector<std::string>{
              "world11/terrainheight.ozb: every one of the 65536 cells has the height 285",
              "world11/terrainheight.ozb: the header of the BMP says 24 bits per pixel, and the folder reads "
              "the file with 8: the header is ignored",
              "world19/terrainheight.ozb: every one of the 65536 cells has the height 0",
              "world19/terrainheight.ozb: the header is not the one of a BMP: the bytes 4 and 5 are "
              R"(not "BM", and the folder alone decides how the file is read)",
              "world73/terrainheight.ozb: every one of the 65536 cells has the height 169.5",
              "world74/terrainheight.ozb: every one of the 65536 cells has the height 169.5",
          });
}

TEST_CASE(
    "[0007-CA-11] the grid of each real height file is read back, and only World11, World19, World73 and "
    "World74 have the same height in every cell") {
    const RealData* data = RealDataOrSkip();
    if (data == nullptr) {
        return;
    }
    // The grids whose cells all have the same height, by their files.
    std::map<std::string, float> flat;
    std::size_t grids = 0;
    for (const CacheEntry& entry : data->check.entries) {
        if (!HeightModeOfEntry(entry)) {
            continue;
        }
        CAPTURE(entry.source);
        ++grids;
        const nexum::assets::HeightField grid = GridOf(*data, entry);
        CHECK(grid.conversionVersion == convert::kConversionVersion);
        CHECK(grid.source == entry.sourceHash);
        CHECK(grid.columns == formats::kHeightGridSide);
        CHECK(grid.rows == formats::kHeightGridSide);
        REQUIRE(grid.heights.size() == formats::kHeightCellCount);
        const float first = grid.heights.front();
        if (std::ranges::all_of(grid.heights, [first](float height) { return height == first; })) {
            flat.emplace(InSmallLetters(entry.source), first);
        }
    }
    CHECK(grids == kHeightFiles);
    CHECK(flat == std::map<std::string, float>{{"world11/terrainheight.ozb", 285.0F},
                                               {"world19/terrainheight.ozb", 0.0F},
                                               {"world73/terrainheight.ozb", 169.5F},
                                               {"world74/terrainheight.ozb", 169.5F}});
}

// ---------------------------------------------------------------------------------------------------------
// The attributes of the maps.

constexpr std::uint64_t kTwoByteAttributeSize = 131'076;
constexpr std::uint64_t kOneByteAttributeSize = 65'540;
constexpr std::size_t kAttributeSide = 256;

// The folders whose attribute file has their own number.
constexpr std::array<int, 49> kAttributeFolders{
    1,  2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 12, 19, 25, 31, 32, 34, 35, 38, 39, 40, 41, 42, 43, 47,
    52, 55, 56, 57, 58, 59, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 78, 79, 80, 81, 82};
// The files with another number: the four variants of the state of a map, and the six that the original game
// never opens, whose header has the map number of their name.
constexpr std::array<std::string_view, 10> kOtherAttributeFiles{
    "world31/encterrain312.att", "world35/encterrain351.att", "world35/encterrain352.att",
    "world40/encterrain401.att", "world1/encterrain7.att",    "world31/encterrain9.att",
    "world32/encterrain9.att",   "world32/encterrain13.att",  "world47/encterrain41.att",
    "world47/encterrain46.att"};
// The files with 1 byte for each cell. The other ones have 2.
constexpr std::array<std::string_view, 12> kOneByteAttributeFiles{
    "world1/encterrain7.att",   "world10/encterrain10.att", "world12/encterrain12.att",
    "world19/encterrain19.att", "world2/encterrain2.att",   "world31/encterrain9.att",
    "world32/encterrain13.att", "world32/encterrain9.att",  "world4/encterrain4.att",
    "world5/encterrain5.att",   "world6/encterrain6.att",   "world7/encterrain7.att"};

// The paths of the 59 files in small letters, in the order of their bytes.
[[nodiscard]] std::vector<std::string> AttributePaths() {
    std::vector<std::string> paths(kOtherAttributeFiles.begin(), kOtherAttributeFiles.end());
    for (const int folder : kAttributeFolders) {
        const std::string number = std::to_string(folder);
        paths.push_back("world" + number + "/encterrain" + number + ".att");
    }
    std::ranges::sort(paths);
    return paths;
}

// The entries of the attributes of the maps, by their paths in small letters.
[[nodiscard]] std::map<std::string, const CacheEntry*, std::less<>>
AttributesByPath(const app::InstallationCheck& check) {
    std::map<std::string, const CacheEntry*, std::less<>> attributes;
    for (const CacheEntry& entry : check.entries) {
        if (app::SourceKindOf(entry.source) == SourceKind::Attributes) {
            attributes.emplace(InSmallLetters(entry.source), &entry);
        }
    }
    return attributes;
}

// The cell grid that the importer makes of an attribute file of the installation, read back from its bytes.
[[nodiscard]] nexum::assets::CellField AttributeGridOf(const RealData& data, const CacheEntry& entry) {
    const std::vector<char> bytes = SourceBytesOf(data, entry);
    const auto file = std::as_bytes(std::span<const char>(bytes));
    const auto numbers = app::AttributeFileNumbersOf(entry.source);
    REQUIRE(numbers.has_value());
    const convert::ConvertedFile converted =
        convert::ConvertAttributeFile(file, *numbers, nexum::core::Sha256Of(file));
    auto grid = nexum::assets::ParseCellField(converted.result);
    REQUIRE_MESSAGE(grid.has_value(), entry.source, ": ", (grid ? std::string() : grid.error().message));
    return std::move(*grid);
}

TEST_CASE("[0008-CA-19] the 59 real attribute files are converted, 47 with 2 bytes per cell and 12 with 1") {
    const RealData* data = RealDataOrSkip();
    if (data == nullptr) {
        return;
    }
    std::vector<std::string> paths;
    std::vector<std::string> oneByte;
    std::map<std::uint64_t, std::size_t> filesOfSize;
    for (const auto& [path, entry] : AttributesByPath(data->check)) {
        CAPTURE(path);
        paths.push_back(path);
        CHECK(entry->outcome == CacheOutcome::Converted);
        CHECK(entry->resultKind == CacheResultKind::CellField);
        ++filesOfSize[entry->sourceSize];
        const std::uint64_t bytesPerCell = entry->sourceSize == kTwoByteAttributeSize ? 2 : 1;
        CHECK(TextOf(CountOf(*entry, convert::kCountAttributeBytesPerCell)) == TextOf(bytesPerCell));
        if (bytesPerCell == 1) {
            oneByte.push_back(path);
        }
    }
    CHECK(paths == AttributePaths());
    CHECK(filesOfSize ==
          std::map<std::uint64_t, std::size_t>{{kOneByteAttributeSize, 12}, {kTwoByteAttributeSize, 47}});
    CHECK(oneByte == std::vector<std::string>(kOneByteAttributeFiles.begin(), kOneByteAttributeFiles.end()));
}

TEST_CASE("[0008-CA-19] the warnings of the real attribute files are the high bytes of 8 files and the map "
          "number of another folder in 6, which the original game never opens") {
    const RealData* data = RealDataOrSkip();
    if (data == nullptr) {
        return;
    }
    std::vector<std::string> warnings;
    for (const auto& [path, entry] : AttributesByPath(data->check)) {
        for (const std::string& message : entry->messages) {
            warnings.push_back(path + ": " + message);
        }
    }
    std::ranges::sort(warnings);
    const std::string highByte =
        " cells have a high byte other than 0, which the reading leaves out, as the original game does";
    const std::string neverOpened = ": the original game never opens this file";
    const std::string world1 = "world1/encterrain7.att: ";
    // Without another warning, the header of each other file has the number of its folder, also in the four
    // variants, and the whole value of the control cell of the folders 1 to 5 is the one of the finding.
    CHECK(
        warnings ==
        std::vector<std::string>{
            world1 + "the control cell (135, 123) has the value 8, and the folder 1 asks for 5" + neverOpened,
            world1 + "the header gives the map number 7, and the folder gives 1" + neverOpened,
            "world31/encterrain31.att: 348" + highByte,
            "world31/encterrain312.att: 348" + highByte,
            "world31/encterrain9.att: the header gives the map number 9, and the folder gives 31" +
                neverOpened,
            "world32/encterrain13.att: the header gives the map number 13, and the folder gives 32" +
                neverOpened,
            "world32/encterrain9.att: the header gives the map number 9, and the folder gives 32" +
                neverOpened,
            "world42/encterrain42.att: 3" + highByte,
            "world43/encterrain43.att: 3" + highByte,
            "world47/encterrain41.att: the header gives the map number 41, and the folder gives 47" +
                neverOpened,
            "world47/encterrain46.att: the header gives the map number 46, and the folder gives 47" +
                neverOpened,
            "world56/encterrain56.att: 337" + highByte,
            "world69/encterrain69.att: 10" + highByte,
            "world74/encterrain74.att: 10" + highByte,
            "world78/encterrain78.att: 45" + highByte,
        });
}

// A control cell of the finding ("Sentinelas"): its file, its place in the grid, y × 256 + x, and its value.
struct RealControlCell {
    std::string_view path{};
    std::size_t cell = 0;
    int value = 0;
};
constexpr std::array<RealControlCell, 5> kRealControlCells{{
    {.path = "world1/encterrain1.att", .cell = 31'623, .value = 5},
    {.path = "world2/encterrain2.att", .cell = 30'947, .value = 4},
    {.path = "world3/encterrain3.att", .cell = 14'288, .value = 5},
    {.path = "world4/encterrain4.att", .cell = 30'650, .value = 5},
    {.path = "world5/encterrain5.att", .cell = 19'393, .value = 5},
}};

TEST_CASE(
    "[0008-CA-19] the grid of each real attribute file is read back, with the 5 control cells, the marks "
    "of a character and the largest attribute of the knowledge center") {
    const RealData* data = RealDataOrSkip();
    if (data == nullptr) {
        return;
    }
    std::map<std::string, nexum::assets::CellField, std::less<>> grids;
    // The files with two cells marked with a character (0x02). Every other one has one.
    std::vector<std::string> twoMarks;
    int largest = 0;
    std::vector<std::string> withTheLargest;
    for (const auto& [path, entry] : AttributesByPath(data->check)) {
        CAPTURE(path);
        nexum::assets::CellField grid = AttributeGridOf(*data, *entry);
        CHECK(grid.conversionVersion == convert::kConversionVersion);
        CHECK(grid.source == entry->sourceHash);
        CHECK(grid.columns == kAttributeSide);
        CHECK(grid.rows == kAttributeSide);
        REQUIRE(grid.cells.size() == kAttributeSide * kAttributeSide);
        const auto marks = std::ranges::count_if(
            grid.cells, [](std::uint8_t attribute) { return (attribute & 0x02U) != 0; });
        if (marks == 2) {
            twoMarks.push_back(path);
        } else {
            CHECK(marks == 1);
        }
        const int greatest = std::ranges::max(grid.cells);
        if (greatest > largest) {
            largest = greatest;
            withTheLargest.clear();
        }
        if (greatest == largest) {
            withTheLargest.push_back(path);
        }
        grids.emplace(path, std::move(grid));
    }
    CHECK(twoMarks == std::vector<std::string>{"world68/encterrain68.att", "world78/encterrain78.att",
                                               "world8/encterrain8.att"});
    CHECK(largest == 92);
    CHECK(withTheLargest == std::vector<std::string>{"world31/encterrain312.att"});
    for (const RealControlCell& control : kRealControlCells) {
        CAPTURE(control.path);
        const auto grid = grids.find(control.path);
        REQUIRE(grid != grids.end());
        CHECK(int{grid->second.cells[control.cell]} == control.value);
    }
}

// ---------------------------------------------------------------------------------------------------------
// The ground of the maps.

constexpr std::size_t kGroundFiles = 49;
constexpr std::uint64_t kGroundFileSize = 196'610;
constexpr std::size_t kGroundSide = 256;
// The largest number of a texture in the 49 files, in both layers.
constexpr std::uint8_t kLastUsedTexture = 13;
constexpr std::uint8_t kNoTexture = 255;
constexpr std::string_view kLorenciaGround = "world1/encterrain1.map";

// The EncTerrain*.map that the game does not open: the eight of a test, the one of a state of the map of the
// folder 40, and the five copies with the number of another map.
constexpr std::array<std::string_view, 14> kClosedGroundFiles{
    "world3/encterraintest3.map",   "world31/encterrain9.map",       "world31/encterraintest31.map",
    "world32/encterrain13.map",     "world32/encterrain9.map",       "world34/encterraintest34.map",
    "world35/encterraintest35.map", "world38/encterraintest38.map",  "world40/encterrain401.map",
    "world40/encterraintest40.map", "world40/encterraintest401.map", "world47/encterrain41.map",
    "world47/encterrain46.map",     "world9/encterraintest9.map"};

// The cells of a texture number in each layer of Lorencia, as the table of section 2 gives them.
struct LorenciaTexture {
    std::uint8_t number;
    std::uint64_t lower;
    std::uint64_t upper;
};
constexpr std::array<LorenciaTexture, 10> kLorenciaTextures{{
    {.number = 0, .lower = 53'106, .upper = 909},
    {.number = 1, .lower = 2'155, .upper = 11'184},
    {.number = 2, .lower = 65, .upper = 1'969},
    {.number = 3, .lower = 1'866, .upper = 387},
    {.number = 4, .lower = 194, .upper = 0},
    {.number = 5, .lower = 7'939, .upper = 289},
    {.number = 6, .lower = 54, .upper = 0},
    {.number = 7, .lower = 59, .upper = 3'673},
    {.number = 8, .lower = 98, .upper = 3'340},
    {.number = kNoTexture, .lower = 0, .upper = 43'785},
}};

// The entries of the ground of the maps, by their paths in small letters.
[[nodiscard]] std::map<std::string, const CacheEntry*, std::less<>>
GroundsByPath(const app::InstallationCheck& check) {
    std::map<std::string, const CacheEntry*, std::less<>> grounds;
    for (const CacheEntry& entry : check.entries) {
        if (app::SourceKindOf(entry.source) == SourceKind::Ground) {
            grounds.emplace(InSmallLetters(entry.source), &entry);
        }
    }
    return grounds;
}

// The tile grid that the importer makes of a ground file of the installation, read back from its bytes.
[[nodiscard]] nexum::assets::TileField GroundGridOf(const RealData& data, const CacheEntry& entry) {
    const std::vector<char> bytes = SourceBytesOf(data, entry);
    const auto file = std::as_bytes(std::span<const char>(bytes));
    const auto number = app::GroundFileNumberOf(entry.source);
    REQUIRE(number.has_value());
    const convert::ConvertedFile converted =
        convert::ConvertGroundFile(file, *number, nexum::core::Sha256Of(file));
    auto grid = nexum::assets::ParseTileField(converted.result);
    REQUIRE_MESSAGE(grid.has_value(), entry.source, ": ", (grid ? std::string() : grid.error().message));
    return std::move(*grid);
}

using CellsOfNumber = std::map<std::uint8_t, std::uint64_t>;

// The cells of a layer with each number.
[[nodiscard]] CellsOfNumber CellsOfEachNumber(const std::vector<std::uint8_t>& layer) {
    CellsOfNumber cells;
    for (const std::uint8_t number : layer) {
        ++cells[number];
    }
    return cells;
}

// The counts of the entry of a map are the cells of each number of the layer.
void CheckLayerCounts(const CacheEntry& entry, convert::GroundLayer layer, const CellsOfNumber& cells) {
    for (const auto& [number, count] : cells) {
        const std::string name = convert::GroundTextureCountName({.layer = layer, .number = number});
        CAPTURE(name);
        CHECK(TextOf(CountOf(entry, name)) == TextOf(count));
    }
}

TEST_CASE("[0010-CA-12] the 49 real ground files are converted without a failure or a warning, and the 14 "
          "other EncTerrain .map stay closed, as every other .map") {
    const RealData* data = RealDataOrSkip();
    if (data == nullptr) {
        return;
    }
    // The folders with a ground of their own are the ones with attributes of their own.
    std::vector<std::string> expected;
    for (const int folder : kAttributeFolders) {
        const std::string number = std::to_string(folder);
        expected.push_back("world" + number + "/encterrain" + number + ".map");
    }
    std::ranges::sort(expected);
    std::vector<std::string> paths;
    for (const auto& [path, entry] : GroundsByPath(data->check)) {
        CAPTURE(path);
        paths.push_back(path);
        CHECK(entry->outcome == CacheOutcome::Converted);
        CHECK(entry->resultKind == CacheResultKind::TileField);
        CHECK(entry->sourceSize == kGroundFileSize);
        // So the version is 0, and every number is of a texture or none.
        CHECK(entry->messages.empty());
    }
    CHECK(paths.size() == kGroundFiles);
    CHECK(paths == expected);

    // Of the .map that are not opened, the EncTerrain are these 14, and the others are the loose Terrain.
    std::vector<std::string> closed;
    for (const std::string& path : data->closedMaps) {
        CAPTURE(path);
        const std::string_view name = std::string_view(path).substr(path.find('/') + 1);
        if (name.starts_with("encterrain")) {
            closed.push_back(path);
        } else {
            CHECK(name.starts_with("terrain"));
        }
    }
    CHECK(closed == std::vector<std::string>(kClosedGroundFiles.begin(), kClosedGroundFiles.end()));
}

TEST_CASE("[0010-CA-12] the grid of each real ground file is read back, with only the textures from 0 to 13, "
          "and none in the upper layer, and its entry counts every cell") {
    const RealData* data = RealDataOrSkip();
    if (data == nullptr) {
        return;
    }
    std::size_t grids = 0;
    for (const auto& [path, entry] : GroundsByPath(data->check)) {
        CAPTURE(path);
        ++grids;
        const nexum::assets::TileField grid = GroundGridOf(*data, *entry);
        CHECK(grid.conversionVersion == convert::kConversionVersion);
        CHECK(grid.source == entry->sourceHash);
        CHECK(grid.columns == kGroundSide);
        CHECK(grid.rows == kGroundSide);
        const CellsOfNumber lower = CellsOfEachNumber(grid.lower);
        const CellsOfNumber upper = CellsOfEachNumber(grid.upper);
        CHECK(lower.rbegin()->first <= kLastUsedTexture);
        CHECK(std::ranges::all_of(upper, [](const auto& cells) {
            return cells.first <= kLastUsedTexture || cells.first == kNoTexture;
        }));
        CheckLayerCounts(*entry, convert::GroundLayer::Lower, lower);
        CheckLayerCounts(*entry, convert::GroundLayer::Upper, upper);
        // Nothing else but the mixed cells.
        CHECK(CountOf(*entry, convert::kCountGroundMixedCells).has_value());
        CHECK(entry->counts.size() == lower.size() + upper.size() + 1);
    }
    CHECK(grids == kGroundFiles);
}

// How many cells of a ground, of the ones with x and y from 0 to 254, are of each case of the table of
// section 3.
struct MixOfCells {
    std::uint64_t onlyLower = 0;
    std::uint64_t both = 0;
    std::uint64_t blendWithoutUpper = 0;
    std::uint64_t onlyUpper = 0;

    friend bool operator==(const MixOfCells&, const MixOfCells&) = default;
};

// The blends of the corners (x, y), (x+1, y), (x+1, y+1) and (x, y+1) of a cell.
[[nodiscard]] std::array<int, 4> CornersOf(const nexum::assets::TileField& grid, std::size_t x,
                                           std::size_t y) {
    const std::size_t cell = (y * kGroundSide) + x;
    return {grid.blend[cell], grid.blend[cell + 1], grid.blend[cell + kGroundSide + 1],
            grid.blend[cell + kGroundSide]};
}

[[nodiscard]] MixOfCells MixOf(const nexum::assets::TileField& grid) {
    MixOfCells mix;
    for (std::size_t y = 0; y < kGroundSide - 1; ++y) {
        for (std::size_t x = 0; x < kGroundSide - 1; ++x) {
            const std::array<int, 4> corners = CornersOf(grid, x, y);
            const int sum = corners[0] + corners[1] + corners[2] + corners[3];
            if (sum == 0) {
                ++mix.onlyLower;
            } else if (sum == 4 * 255) {
                ++mix.onlyUpper;
            } else if (grid.upper[(y * kGroundSide) + x] == kNoTexture) {
                ++mix.blendWithoutUpper;
            } else {
                ++mix.both;
            }
        }
    }
    return mix;
}

// The grid of Lorencia, whose file is the one that the knowledge center measured.
[[nodiscard]] nexum::assets::TileField LorenciaGrid(const RealData& data, const CacheEntry& entry) {
    CHECK(nexum::core::ToString(entry.sourceHash) ==
          "0a41f3349c3b50efcbfc7559bf389b611668ad4cba315dfee13310c00af81a54");
    return GroundGridOf(data, entry);
}

TEST_CASE(
    "[0010-CA-12] the ground of Lorencia has the cells of each texture and of each kind of mix that the "
    "knowledge center measured") {
    const RealData* data = RealDataOrSkip();
    if (data == nullptr) {
        return;
    }
    const auto grounds = GroundsByPath(data->check);
    REQUIRE(grounds.contains(kLorenciaGround));
    const CacheEntry& entry = *grounds.find(kLorenciaGround)->second;
    const nexum::assets::TileField grid = LorenciaGrid(*data, entry);

    CellsOfNumber lower;
    CellsOfNumber upper;
    for (const LorenciaTexture& texture : kLorenciaTextures) {
        if (texture.lower > 0) {
            lower.emplace(texture.number, texture.lower);
        }
        if (texture.upper > 0) {
            upper.emplace(texture.number, texture.upper);
        }
    }
    CHECK(CellsOfEachNumber(grid.lower) == lower);
    CHECK(CellsOfEachNumber(grid.upper) == upper);
    CHECK(MixOf(grid) ==
          MixOfCells{.onlyLower = 43'097, .both = 20'170, .blendWithoutUpper = 203, .onlyUpper = 1'555});
    CHECK(TextOf(CountOf(entry, convert::kCountGroundMixedCells)) == "20170");
}

TEST_CASE(
    "[0010-CA-12] the ground of Lorencia has the example cells and the blends of the knowledge center") {
    const RealData* data = RealDataOrSkip();
    if (data == nullptr) {
        return;
    }
    const auto grounds = GroundsByPath(data->check);
    REQUIRE(grounds.contains(kLorenciaGround));
    const nexum::assets::TileField grid = LorenciaGrid(*data, *grounds.find(kLorenciaGround)->second);

    struct Example {
        std::size_t x;
        std::size_t y;
        int lower;
        int upper;
        std::array<int, 4> corners;
    };
    for (const Example& example :
         {Example{.x = 143, .y = 123, .lower = 3, .upper = 255, .corners = {0, 0, 0, 0}},
          Example{.x = 166, .y = 127, .lower = 3, .upper = 2, .corners = {178, 153, 153, 178}},
          Example{.x = 181, .y = 126, .lower = 0, .upper = 2, .corners = {0, 0, 255, 255}},
          Example{.x = 150, .y = 115, .lower = 0, .upper = 0, .corners = {255, 255, 229, 255}},
          Example{.x = 184, .y = 121, .lower = 0, .upper = 255, .corners = {0, 0, 0, 0}}}) {
        CAPTURE(example.x);
        CAPTURE(example.y);
        const std::size_t cell = (example.y * kGroundSide) + example.x;
        CHECK(int{grid.lower[cell]} == example.lower);
        CHECK(int{grid.upper[cell]} == example.upper);
        CHECK(CornersOf(grid, example.x, example.y) == example.corners);
    }
    CHECK(std::set<int>(grid.blend.begin(), grid.blend.end()) ==
          std::set<int>{0, 25, 50, 51, 76, 101, 102, 127, 152, 153, 178, 203, 204, 228, 229, 254, 255});
}

TEST_CASE("[0010-CA-12] a second import of the 49 real ground files keeps them all, and writes no grid "
          "again") {
    const RealData* data = RealDataOrSkip();
    if (data == nullptr) {
        return;
    }
    const std::filesystem::path root = muimport::tests::FreshFolder("real_ground");
    const std::filesystem::path place = root / "Cache";
    auto cache = muimport::output::CacheFolder::Check(data->folder, place);
    REQUIRE(cache.has_value());
    REQUIRE(cache->Create().has_value());
    const auto first = app::ImportInstallation(data->folder, data->grounds, *cache);
    REQUIRE(first.has_value());
    CHECK(first->check.entries.size() == kGroundFiles);
    CHECK(first->kept.empty());
    const auto written = muimport::tests::FolderSnapshot(place / "ground");
    CHECK(written.size() == kGroundFiles);

    const auto second = app::ImportInstallation(data->folder, data->grounds, *cache);
    REQUIRE(second.has_value());
    CHECK(second->kept.size() == kGroundFiles);
    CHECK(second->removed.empty());
    CHECK(second->check.entries == first->check.entries);
    // The snapshot has the size and the time of the last write of each grid.
    CHECK(muimport::tests::FolderSnapshot(place / "ground") == written);
    // Nothing made from the files of the game stays behind.
    std::filesystem::remove_all(root);
}

// ---------------------------------------------------------------------------------------------------------
// The data tables.

// A table of the finding: its path in small letters and what the finding measured of it, each number only
// where the finding gives it.
struct RealTable {
    std::string_view path{};
    std::optional<std::uint64_t> size{};
    // In small hexadecimal digits; empty when the finding does not give it.
    std::string_view sha256{};
    std::optional<std::uint32_t> checksum{};
    std::optional<std::uint64_t> records{};
    std::optional<std::uint32_t> recordSize{};
};

// The tables with a profile, the minimaps aside, in the order of the finding (2.1), with the numbers of 4.2.
// The sizes without a SHA-256 are the ones of 2.1. The 2288 texts of the QuestWords are the same in the three
// languages ("Armadilhas", item 10).
constexpr std::array<RealTable, 37> kTables{{
    {.path = "gate.bmd",
     .size = 7'168,
     .sha256 = "dfcd55e110a49985ded2fda42b9bdf43274bf9929f5590b594c9566b747f8640"},
    {.path = "local/filter.bmd",
     .size = 20'004,
     .sha256 = "9060afae7dd79a2f46e1a919971335fdf48f64d24bbfa0d5582cfc6a1953a45e",
     .checksum = 0x8D1CFC0AU},
    {.path = "local/filtername.bmd",
     .size = 10'004,
     .sha256 = "6028a636657a583adfae3ce15fadcc4195c2ef47819c1a326572dc1c3337032f",
     .checksum = 0x7DF0F3B2U},
    {.path = "local/itemaddoption.bmd",
     .size = 131'072,
     .sha256 = "ac353b985dc40582627a3ec8ddfbff4a6f04fb97546094f4d080e2efe9507b2f"},
    {.path = "local/itemsettype.bmd",
     .size = 32'772,
     .sha256 = "75627df8bb200b16bab10eb313ac5415bec017ab2632a438c11eb6fdf3bd1498",
     .checksum = 0xBD3C50A0U},
    {.path = "local/eng/itemsetoption_eng.bmd",
     .size = 7'044,
     .sha256 = "fc88f2668feffcee653be49fea341dfbd9a0240b8c2d63deffa62464fc9a4590",
     .checksum = 0x210EFC8DU},
    {.path = "local/por/itemsetoption_por.bmd", .size = 7'044},
    {.path = "local/spn/itemsetoption_spn.bmd", .size = 7'044},
    {.path = "local/mix.bmd",
     .size = 65'000,
     .sha256 = "fa3f7a4bd3b35846812492864c0d36ce4753cc9583d25c1a09d6dcd363629894",
     .records = 99},
    {.path = "local/pet.bmd",
     .size = 2'512,
     .sha256 = "942adef5b76cdfb7acfc317f6334f8311daf2ccd352bd58403222b726f1f73ff",
     .checksum = 0x4D2BD765U,
     .records = 6},
    {.path = "local/npcdialogue.bmd",
     .size = 5'104,
     .sha256 = "9b7dbdc700da0b9886f6707047c613968d58aecab8fd8df62d137adf8cd1ba92"},
    {.path = "local/questprogress.bmd",
     .size = 37'515,
     .sha256 = "7a06127781fffac83d993d1cdc1f7d1f63a320c790702cf6181165771d82be52"},
    {.path = "local/eng/questwords_eng.bmd",
     .size = 273'861,
     .sha256 = "2487b6e90ac044f70506936add51eb069c4c6a4a7451e2aaa831d5ed0da2297e",
     .records = 2'288},
    {.path = "local/por/questwords_por.bmd",
     .sha256 = "f478e6a5f91cd749c2cbb059a9431e533a7b03081b9292f66a6f17785eab8779",
     .records = 2'288},
    {.path = "local/spn/questwords_spn.bmd",
     .sha256 = "239dbfd51997071c5023067fd1f22ce85344eb39b666db4b13d35d80c11fb91d",
     .records = 2'288},
    {.path = "local/eng/quest_eng.bmd",
     .size = 148'800,
     .sha256 = "561994c1857edf66c253d868c9babc9b86ab41af104ec162c4131e3bd850f89b"},
    {.path = "local/por/quest_por.bmd",
     .size = 148'800,
     .sha256 = "b5e68e1b787d8801609fbf1f18280adda753dee8d0bedd4502a91d5b677bbe29"},
    {.path = "local/spn/quest_spn.bmd",
     .size = 148'800,
     .sha256 = "2ac66084260538aaa45a0382186060f645efa2911df4afc2c4e8ea4a7967fe1e"},
    {.path = "local/eng/skill_eng.bmd",
     .size = 70'204,
     .sha256 = "8ca29f43317552a639fea84153dafb1cc263453318bbbe6d40ca41caacb69982",
     .checksum = 0x34DA73E4U,
     .recordSize = 108},
    {.path = "local/por/skill_por.bmd",
     .size = 57'204,
     .sha256 = "121f332542b94e46cfdb38b4b78801aaac8f26280e669676683d0c0067bbc311",
     .checksum = 0x058FDA5BU,
     .recordSize = 88},
    {.path = "local/spn/skill_spn.bmd",
     .size = 57'204,
     .sha256 = "2228f8320fa8dadd120632cdb7dbd6f1b80a04d0294d61d742fb52ffd207ec83",
     .checksum = 0xED583608U,
     .recordSize = 88},
    {.path = "local/eng/socketitem_eng.bmd",
     .size = 15'600,
     .sha256 = "5b995194ff399e91f4c50d751523f2e7bceb26fcbe775c99b0ff2d58c4b474e6"},
    {.path = "local/por/socketitem_por.bmd", .size = 15'600},
    {.path = "local/spn/socketitem_spn.bmd", .size = 15'600},
    {.path = "local/eng/movereq_eng.bmd",
     .size = 4'204,
     .sha256 = "bbd2c2ec01842f9b296fe21ca0f8d4e815e95ac025277edeec6161afbe74c81c",
     .records = 37},
    {.path = "local/por/movereq_por.bmd",
     .size = 4'204,
     .sha256 = "4d513f2d4fbe25b6ca55d7247bfb75efececbb2882b5678c969bfe91989cafbc",
     .records = 37},
    {.path = "local/spn/movereq_spn.bmd",
     .size = 4'204,
     .sha256 = "40b0719631ed395e48619dc0dca5616e22510a6ac76a07edc57f6db5163d1085",
     .records = 37},
    {.path = "local/eng/jewelofharmonyoption_eng.bmd",
     .size = 5'400,
     .sha256 = "8994bfd95e724d4a066fbdedc3f34dc03baa6ed3fb37f10e69c31f81f791e913"},
    {.path = "local/por/jewelofharmonyoption_por.bmd", .size = 5'400},
    {.path = "local/spn/jewelofharmonyoption_spn.bmd", .size = 5'400},
    {.path = "local/eng/slide_eng.bmd",
     .size = 41'008,
     .sha256 = "e029f7e6dd0610dfe5d3aa17bc98ca50cf2bde43520e09746c407ccdd5667662"},
    {.path = "local/por/slide_por.bmd", .size = 41'008},
    {.path = "local/spn/slide_spn.bmd", .size = 41'008},
    {.path = "local/masterskilltreedata.bmd",
     .size = 12'292,
     .sha256 = "f788a755320ee272565023f278974069245b0b77495c0564f495b4598695a032",
     .checksum = 0x6340D54CU},
    {.path = "local/eng/masterskilltooltip_eng.bmd",
     .size = 315'396,
     .sha256 = "702a92bab2c23b1083b2bb7b78700081dd70c3d119fa8e8c7a606a873e87dd13",
     .checksum = 0x444C18C4U},
    {.path = "local/credit.bmd",
     .size = 13'200,
     .sha256 = "0c14720d00bf24f6cd7f864b3f3e90f1a180592886c505bb3c49be62a5831f83"},
    {.path = "world74/cwscript74.cws",
     .size = 288,
     .sha256 = "54609a4931208e43682d5818330f9b2690fce170d573d4e94a3ab6267c4d0048",
     .records = 10},
}};

// The minimaps: the same 20 worlds in the three languages (2.1). The finding gives the hash and the checksum
// of one of them.
constexpr std::array<std::string_view, 3> kLanguages{"eng", "por", "spn"};
constexpr std::array<int, 20> kMinimapWorlds{1,  2,  3,  4,  5,  8,  9,  11, 32, 34,
                                             35, 38, 39, 42, 52, 57, 58, 64, 81, 82};
constexpr std::uint64_t kMinimapSize = 11'649;
constexpr RealTable kMinimapOfTheFinding{
    .path = "local/eng/minimap/minimap_world1_eng.bmd",
    .size = kMinimapSize,
    .sha256 = "bce8c01bbcd11556e3ec80512cf447521cd01fa65dff1d5fb0fdeea12521d29c",
    .checksum = 0x58A8C2F1U};

// The 96 .bmd and the .cws with a profile.
constexpr std::size_t kTablesWithProfile = 97;

[[nodiscard]] std::vector<std::string> MinimapPaths() {
    std::vector<std::string> paths;
    paths.reserve(kLanguages.size() * kMinimapWorlds.size());
    for (const std::string_view language : kLanguages) {
        for (const int world : kMinimapWorlds) {
            const std::string name(language);
            paths.push_back("local/" + name + "/minimap/minimap_world" + std::to_string(world) + "_" + name +
                            ".bmd");
        }
    }
    return paths;
}

// The tables of the check, by their paths in small letters.
struct FoundTable {
    const CacheEntry* entry = nullptr;
    const TableCheck* check = nullptr;
};

[[nodiscard]] std::map<std::string, FoundTable, std::less<>>
TablesByPath(const app::InstallationCheck& check) {
    std::map<std::string, FoundTable, std::less<>> tables;
    for (const app::CheckedTable& table : check.tables) {
        const CacheEntry& entry = check.entries[table.entry];
        tables.emplace(InSmallLetters(entry.source), FoundTable{.entry = &entry, .check = &table.check});
    }
    return tables;
}

// A table of the check against the numbers of the finding, and the same as its profile.
void CheckRealTable(const FoundTable& found, const RealTable& expected) {
    CHECK(found.entry->outcome == CacheOutcome::Checked);
    CHECK(found.check->warnings == std::vector<std::string>{});
    CHECK(TextOf(found.check->storedChecksum) == TextOf(found.check->computedChecksum));
    CHECK(TextOf(found.check->recordSize) == TextOf(expected.recordSize));
    CHECK(TextOf(found.check->records) == TextOf(expected.records));
    if (expected.size) {
        CHECK(found.check->size == *expected.size);
        CHECK(found.entry->sourceSize == *expected.size);
    }
    if (!expected.sha256.empty()) {
        CHECK(nexum::core::ToString(found.entry->sourceHash) == expected.sha256);
    }
    if (expected.checksum) {
        CHECK(TextOf(found.check->storedChecksum) == TextOf(expected.checksum));
    }
}

// The values of the quantities of a table, in the order of its header.
[[nodiscard]] std::vector<std::int64_t> QuantitiesOf(const TableCheck& check) {
    std::vector<std::int64_t> values;
    for (const formats::TableQuantity& quantity : check.quantities) {
        values.push_back(quantity.value);
    }
    return values;
}

TEST_CASE("[0007-CA-11] the 96 real tables and the path of the camera at the login are the same as their "
          "profiles, with the sizes, the checksums, the counts and the hashes of the knowledge center") {
    const RealData* data = RealDataOrSkip();
    if (data == nullptr) {
        return;
    }
    const auto tables = TablesByPath(data->check);
    std::vector<std::string> paths;
    for (const auto& [path, table] : tables) {
        paths.push_back(path);
    }
    std::vector<std::string> expectedPaths = MinimapPaths();
    for (const RealTable& table : kTables) {
        expectedPaths.emplace_back(table.path);
    }
    std::ranges::sort(expectedPaths);
    REQUIRE(expectedPaths.size() == kTablesWithProfile);
    REQUIRE(paths == expectedPaths);

    for (const RealTable& expected : kTables) {
        CAPTURE(expected.path);
        CheckRealTable(tables.find(expected.path)->second, expected);
    }
    for (const std::string& path : MinimapPaths()) {
        CAPTURE(path);
        const FoundTable& found = tables.find(path)->second;
        CheckRealTable(found, RealTable{.path = path, .size = kMinimapSize});
        CHECK(found.check->storedChecksum.has_value());
    }
    CheckRealTable(tables.find(kMinimapOfTheFinding.path)->second, kMinimapOfTheFinding);
}

TEST_CASE("[0007-CA-11] the quantities of the headers of the real tables are the ones of the knowledge "
          "center") {
    const RealData* data = RealDataOrSkip();
    if (data == nullptr) {
        return;
    }
    using Values = std::vector<std::int64_t>;
    // The finding, 4.2. The pet has A = 50 and N = 6, and the movereq uses 37 of its 50 places.
    const std::map<std::string, Values, std::less<>> expected{
        {"local/mix.bmd", Values{80, 1, 1, 1, 2, 2, 1, 1, 4, 1, 1, 1, 2, 1}},
        {"local/pet.bmd", Values{50, 6}},
        {"local/eng/movereq_eng.bmd", Values{37}},
        {"local/por/movereq_por.bmd", Values{37}},
        {"local/spn/movereq_spn.bmd", Values{37}},
        {"world74/cwscript74.cws", Values{10}},
    };
    std::map<std::string, Values, std::less<>> found;
    for (const auto& [path, table] : TablesByPath(data->check)) {
        if (Values values = QuantitiesOf(*table.check); !values.empty()) {
            found.emplace(path, std::move(values));
        }
    }
    CHECK(found == expected);
}

// The files without a profile whose whole path and hash the finding gives (2.2 and 4.2).
constexpr std::size_t kModelsWithoutProfile = 60;
constexpr std::array<RealTable, 5> kWithoutProfile{{
    {.path = "local/eng/itemsettype.bmd",
     .size = 32'772,
     .sha256 = "75627df8bb200b16bab10eb313ac5415bec017ab2632a438c11eb6fdf3bd1498"},
    {.path = "local/por/skill.bmd",
     .size = 52'804,
     .sha256 = "80f3144aca954ec5463cffb995ef051669fd417bad217071a6c664452d6fa4b5"},
    {.path = "local/spn/skill.bmd",
     .size = 52'804,
     .sha256 = "80f3144aca954ec5463cffb995ef051669fd417bad217071a6c664452d6fa4b5"},
    {.path = "local/skill.bmd",
     .size = 48'004,
     .sha256 = "789515cd4f99e03701149a34fd6a50aa95a508cd58872a07b23b44a6c17efa02"},
    {.path = "world78/cwscript78.cws",
     .size = 1'044,
     .sha256 = "7f2886a3684ce9ba0ae7a34bada02c81d2072d72f6819d547a1516c10f174c37"},
}};

TEST_CASE(
    "[0007-CA-11] 60 real .bmd that are not models and World78/CWScript78.cws have no profile, and stay "
    "as another content") {
    const RealData* data = RealDataOrSkip();
    if (data == nullptr) {
        return;
    }
    std::map<std::string, const CacheEntry*, std::less<>> withoutProfile;
    std::vector<std::string> scripts;
    for (const CacheEntry& entry : data->check.entries) {
        const std::optional<SourceKind> kind = app::SourceKindOf(entry.source);
        if (kind != SourceKind::Model && kind != SourceKind::ScriptWithoutProfile) {
            continue;
        }
        CAPTURE(entry.source);
        CHECK(entry.outcome == CacheOutcome::OtherContent);
        CHECK(entry.messages == std::vector<std::string>{});
        withoutProfile.emplace(InSmallLetters(entry.source), &entry);
        if (kind == SourceKind::ScriptWithoutProfile) {
            scripts.push_back(InSmallLetters(entry.source));
        }
    }
    CHECK(scripts == std::vector<std::string>{"world78/cwscript78.cws"});
    CHECK(withoutProfile.size() == kModelsWithoutProfile + scripts.size());
    for (const RealTable& expected : kWithoutProfile) {
        CAPTURE(expected.path);
        const auto found = withoutProfile.find(expected.path);
        REQUIRE(found != withoutProfile.end());
        CHECK(found->second->sourceSize == *expected.size);
        CHECK(nexum::core::ToString(found->second->sourceHash) == expected.sha256);
    }
}

// ---------------------------------------------------------------------------------------------------------
// The audio files.

// The audio files of a folder right below the data folder, summed as the knowledge center measured them.
struct AudioSummary {
    std::size_t files = 0;
    std::uint64_t bytes = 0;
    // The files of each kind, with the bits per sample of a WAV and the version and the layer of an MP3.
    std::map<std::string, std::size_t> kinds;
    std::map<std::uint64_t, std::size_t> channels;
    std::map<std::uint64_t, std::size_t> sampleRates;
    // The path of each file in small letters and its warnings, for each one that has any.
    std::vector<std::string> warnings;
};

// The kind of an audio file as this test writes it: "PCM 16", "ADPCM", "MPEG-1 layer 3", "Ogg Vorbis" or
// "other".
[[nodiscard]] std::string KindText(const CacheEntry& entry) {
    const std::optional<std::uint64_t> code = CountOf(entry, convert::kCountAudioKind);
    const std::optional<AudioKind> kind = code ? convert::AudioKindOfCode(*code) : std::nullopt;
    if (kind == AudioKind::WavPcm) {
        return "PCM " + std::to_string(CountOf(entry, convert::kCountAudioBitsPerSample).value_or(0));
    }
    if (kind == AudioKind::WavAdpcm) {
        return "ADPCM";
    }
    if (kind == AudioKind::Mp3) {
        return "MPEG-" + std::to_string(CountOf(entry, convert::kCountAudioMpegVersion).value_or(0)) +
               " layer " + std::to_string(CountOf(entry, convert::kCountAudioMpegLayer).value_or(0));
    }
    return kind == AudioKind::OggVorbis ? "Ogg Vorbis" : "other";
}

// The audio files of the installation right below `folder`, a path in small letters that ends with "/".
[[nodiscard]] AudioSummary SummaryOf(const app::InstallationCheck& check, std::string_view folder) {
    AudioSummary summary;
    for (const CacheEntry& entry : check.entries) {
        const std::optional<SourceKind> kind = app::SourceKindOf(entry.source);
        const std::string path = InSmallLetters(entry.source);
        if (!kind || !convert::AudioExtensionOf(*kind) || !path.starts_with(folder)) {
            continue;
        }
        CAPTURE(entry.source);
        CHECK(entry.outcome == CacheOutcome::Checked);
        ++summary.files;
        summary.bytes += entry.sourceSize;
        ++summary.kinds[KindText(entry)];
        ++summary.channels[CountOf(entry, convert::kCountAudioChannels).value_or(0)];
        ++summary.sampleRates[CountOf(entry, convert::kCountAudioSampleRate).value_or(0)];
        for (const std::string& message : entry.messages) {
            summary.warnings.push_back(path + ": " + message);
        }
    }
    return summary;
}

TEST_CASE("[0007-CA-11] the 911 real effects have the kinds, the channels and the sample rates of the "
          "knowledge center") {
    const RealData* data = RealDataOrSkip();
    if (data == nullptr) {
        return;
    }
    const AudioSummary effects = SummaryOf(data->check, "sound/");
    CHECK(effects.files == 911);
    CHECK(effects.bytes == 217'295'345);
    CHECK(effects.kinds == std::map<std::string, std::size_t>{{"ADPCM", 1}, {"PCM 16", 802}, {"PCM 8", 108}});
    CHECK(effects.channels == std::map<std::uint64_t, std::size_t>{{1, 459}, {2, 452}});
    REQUIRE_FALSE(effects.sampleRates.empty());
    CHECK(effects.sampleRates.begin()->first == 6'116);
    CHECK(effects.sampleRates.rbegin()->first == 55'400);
    std::size_t otherRates = 0;
    for (const auto& [rate, files] : effects.sampleRates) {
        if (rate == 44'100) {
            CHECK(files == 491);
        } else if (rate == 22'050) {
            CHECK(files == 387);
        } else {
            otherRates += files;
        }
    }
    CHECK(otherRates == 33);
    CHECK(effects.warnings == std::vector<std::string>{});
}

TEST_CASE("[0007-CA-11] the 47 real songs have the kinds, the channels and the sample rate of the knowledge "
          "center") {
    const RealData* data = RealDataOrSkip();
    if (data == nullptr) {
        return;
    }
    const AudioSummary songs = SummaryOf(data->check, "music/");
    CHECK(songs.files == 47);
    CHECK(songs.bytes == 125'012'404);
    CHECK(songs.kinds == std::map<std::string, std::size_t>{{"MPEG-1 layer 3", 44}, {"Ogg Vorbis", 3}});
    CHECK(songs.channels == std::map<std::uint64_t, std::size_t>{{2, 47}});
    CHECK(songs.sampleRates == std::map<std::uint64_t, std::size_t>{{44'100, 47}});
    CHECK(songs.warnings == std::vector<std::string>{});
}

TEST_CASE(
    "[0007-CA-11] the audio files of the installation are only in the folders of the effects and of the "
    "songs, whose hashes are the ones of the knowledge center") {
    const RealData* data = RealDataOrSkip();
    if (data == nullptr) {
        return;
    }
    const auto isAudio = [](const CacheEntry& entry) {
        const std::optional<SourceKind> kind = app::SourceKindOf(entry.source);
        return kind && convert::AudioExtensionOf(*kind);
    };
    CHECK(std::ranges::count_if(data->check.entries, isAudio) == 911 + 47);
    std::map<std::string, std::string> hashes;
    for (const app::AudioFolder& folder : data->check.audioFolders) {
        hashes.emplace(InSmallLetters(folder.name),
                       folder.hash ? nexum::core::ToString(*folder.hash) : "none");
    }
    CHECK(hashes == std::map<std::string, std::string>{
                        {"music", "0aae34a141644482edbcf511947b00ffd868810b72a5b632db29985f5d2dc975"},
                        {"sound", "8df41e3ed20a0a5caaed30caeb2818d44db20b4bd3d769e4dab74e54969b3b1c"},
                    });
}

} // namespace
