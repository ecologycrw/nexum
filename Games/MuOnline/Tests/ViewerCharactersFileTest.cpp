// The data file of the characters and of the monsters, as the viewer finds it in the VFS (CA-04 and CA-08 of
// slice 6): the file of the repository is read whole, and a file that is missing, cut or too large leaves the
// reason, which names the file. The VFS of these tests keeps its files in memory, with a model of the cache
// beside the data file; the tests of MuClient (App/CMakeLists.txt) find the file in the folder data next to
// the program.
#include <doctest/doctest.h>

#include <chrono>
#include <cstddef>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Mu/Characters/CharactersData.hpp"
#include "Mu/Viewer/CharactersFile.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Core/Json.hpp"
#include "ViewerSetup.hpp"

using mu::viewer::kCharactersFileName;
using mu::viewer::ReadCharactersFile;
using viewer_setup::Bytes;
using viewer_setup::MemorySource;

namespace {

// The text of a file, as it is on the disk.
[[nodiscard]] std::string FileText(const char* path) {
    std::ifstream input(path, std::ios::binary);
    REQUIRE_MESSAGE(input.good(), "could not open ", path);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

[[nodiscard]] Bytes TextBytes(std::string_view text) {
    Bytes bytes(text.size());
    for (std::size_t at = 0; at < text.size(); ++at) {
        bytes[at] = static_cast<std::byte>(text[at]);
    }
    return bytes;
}

// A VFS with the model of the test and, when it is given, the data file with `text`.
[[nodiscard]] std::unique_ptr<nexum::assets::Vfs> VfsWith(const std::string* text) {
    std::vector<MemorySource::File> files;
    files.push_back(MemorySource::File{.name = std::string(viewer_setup::kModelPath),
                                       .bytes = viewer_setup::BytesOf(viewer_setup::TestModel())});
    if (text != nullptr) {
        files.push_back(
            MemorySource::File{.name = std::string(kCharactersFileName), .bytes = TextBytes(*text)});
    }
    auto vfs = std::make_unique<nexum::assets::Vfs>();
    const auto mounted =
        vfs->Mount(std::make_unique<MemorySource>(std::move(files), std::chrono::milliseconds{0}), 0);
    REQUIRE_MESSAGE(mounted.has_value(), (mounted ? std::string{} : mounted.error().message));
    return vfs;
}

[[nodiscard]] std::string ReasonFor(const std::string* text) {
    const auto vfs = VfsWith(text);
    const auto data = ReadCharactersFile(*vfs);
    REQUIRE_FALSE(data.has_value());
    return data.error().message;
}

} // namespace

TEST_CASE("[0006-CA-04] the viewer reads the data file of the repository through the VFS") {
    const std::string text = FileText(NEXUM_CHARACTERS_FILE);
    const auto vfs = VfsWith(&text);

    const auto data = ReadCharactersFile(*vfs);
    REQUIRE_MESSAGE(data.has_value(), (data ? std::string{} : data.error().message));
    // The counts of the file of the repository (CharactersFileTest.cpp checks each entry).
    CHECK(data->playerActions.size() == 16);
    CHECK(data->classes.size() == 7);
    CHECK(data->monsterModels.size() == 17);
    CHECK(data->monsters.size() == 20);
    CHECK(data->player.model == "player/player");
}

TEST_CASE("[0006-CA-08] a VFS without the data file leaves the reason, which names the file") {
    CHECK(ReasonFor(nullptr) == "could not read characters.json: the file characters.json does not exist");
}

TEST_CASE("[0006-CA-08] a data file cut in the middle leaves the reason of the JSON reader, with its place") {
    const std::string cut = "{\n  \"format\": 1,\n  \"player\": { \"model\": \"player/pla";
    CHECK(ReasonFor(&cut) == "the file characters.json is not valid: the text ends in the middle of the "
                             "value, at line 3, column 35");
}

TEST_CASE("[0006-CA-08] a data file is read up to the limit of the JSON reader, and a larger one is refused "
          "unread") {
    std::string text = FileText(NEXUM_CHARACTERS_FILE);
    REQUIRE(text.size() < nexum::core::kJsonMaxBytes);
    // JSON takes spaces after the value, so the file of the repository grows to the limit and stays valid.
    text.resize(nexum::core::kJsonMaxBytes, ' ');
    const auto vfs = VfsWith(&text);
    const auto data = ReadCharactersFile(*vfs);
    CHECK_MESSAGE(data.has_value(), (data ? std::string{} : data.error().message));

    // One byte more, and the source of the test refuses it before giving its content.
    text.push_back(' ');
    CHECK(ReasonFor(&text) == "could not read characters.json: the test file is larger than the limit");
}
