// The names of the cache of MU, which the importer writes and the game reads (decision 6 of the spec of slice
// 4): the paths of the models and of the textures, with the ASCII letters in small letters (the plan of slice
// 3, "Os nomes no cache"), and the names that the export and the game are given (CA-13 of slice 3). Which
// original file gives each name is tested with the importer (Tools/MuImport/Tests/CacheNamesTest.cpp). Since
// slice 5, the name that --model takes gives the path of the model, and the path of the index of the cache
// gives the name back, for the list of models (CA-11). Since slice 7, the height grid of a map has its name
// too (the plan of slice 7, "As alturas no muimport"), since slice 8, so do its attribute grids (the plan of
// slice 8, "Os atributos no muimport"), and, since slice 10, so does its ground grid (the plan of slice 10,
// "O chão no cache").
#include <doctest/doctest.h>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"

namespace {

using mu::assets::AttributeGridCacheName;
using mu::assets::AttributeGridNumbers;
using mu::assets::AttributeGridNumbersOf;
using mu::assets::CanLookForTexture;
using mu::assets::GroundGridCacheName;
using mu::assets::HeightFieldCacheName;
using mu::assets::ModelCacheName;
using mu::assets::ModelNameOf;
using mu::assets::ModelNameOfPath;
using mu::assets::ModelPathOf;
using mu::assets::ModelPathOfName;
using mu::assets::SmallAsciiLetters;
using mu::assets::TextureCacheName;
using mu::assets::TextureFolderOfModel;
using mu::assets::TextureFolderPathOf;
using mu::assets::TexturePathIn;
using mu::assets::TexturePathsIn;

TEST_CASE("only the ASCII letters become small letters") {
    CHECK(SmallAsciiLetters("Monster/Mon97_R.JPG") == "monster/mon97_r.jpg");
    CHECK(SmallAsciiLetters("AZaz09@[`{") == "azaz09@[`{");
    // The bytes of "Ç" and "É" in UTF-8 stay.
    CHECK(SmallAsciiLetters("A\xC3\x87\xC3\x89") == "a\xC3\x87\xC3\x89");
    CHECK(SmallAsciiLetters("").empty());
}

TEST_CASE(
    "a model is in the folder of the models and a texture in the one of the textures, in small letters") {
    CHECK(ModelCacheName("Monster/Monster97") == "models/monster/monster97.nxmodel");
    CHECK(ModelCacheName("Player") == "models/player.nxmodel");
    CHECK(TextureCacheName("Item/Texture/Sword.jpg") == "textures/item/texture/sword.jpg.ktx2");
    CHECK(TextureCacheName("Interface/Win.b.TGA") == "textures/interface/win.b.tga.ktx2");
    // The same name with the two extensions that the models ask for stays apart.
    CHECK(TextureCacheName("Monster/a.jpg") != TextureCacheName("Monster/a.tga"));
    CHECK(ModelCacheName("A\xC3\x87\xC3\xA9/B") == "models/a\xC3\x87\xC3\xA9/b.nxmodel");
}

// It serves CA-06 of slice 7, which muimport_tests proves with the names that the importer gives.
TEST_CASE("the height grid of a map is in the folder of the heights, in small letters") {
    // The plan of slice 7, "As alturas no muimport": the name of the heights of the first map.
    CHECK(HeightFieldCacheName("World1/TerrainHeight") == "heights/world1/terrainheight.nxheight");
    CHECK(HeightFieldCacheName("world43/terrainheight") == "heights/world43/terrainheight.nxheight");
    CHECK(HeightFieldCacheName("A\xC3\x87\xC3\xA9/B") == "heights/a\xC3\x87\xC3\xA9/b.nxheight");
    // A model with the same name stays apart.
    CHECK(HeightFieldCacheName("World1/TerrainHeight") != ModelCacheName("World1/TerrainHeight"));
}

// It serves CA-08 of slice 8, which muimport_tests proves with the names that the importer gives.
TEST_CASE("an attribute grid of a map is in the folder of its map, with the two numbers in decimal") {
    // The plan of slice 8, "Os atributos no muimport": attributes/world{N}/terrain{M}.nxcells.
    CHECK(AttributeGridCacheName(1, 1) == "attributes/world1/terrain1.nxcells");
    CHECK(AttributeGridCacheName(31, 312) == "attributes/world31/terrain312.nxcells");
    CHECK(AttributeGridCacheName(0, 4'294'967'295U) == "attributes/world0/terrain4294967295.nxcells");
}

// It serves CA-12 of slice 10, which muimport_tests proves with the names that the importer gives.
TEST_CASE("the ground grid of a map is in the folder of the ground, with the number of its map in decimal") {
    // The plan of slice 10, "O chão no cache": ground/world{N}.nxtiles.
    CHECK(GroundGridCacheName(1) == "ground/world1.nxtiles");
    CHECK(GroundGridCacheName(82) == "ground/world82.nxtiles");
    CHECK(GroundGridCacheName(4'294'967'295U) == "ground/world4294967295.nxtiles");
}

TEST_CASE("[0008-CA-13] the path of an attribute grid gives its two numbers back, and any other path gives "
          "nothing") {
    CHECK(AttributeGridNumbersOf("attributes/world1/terrain1.nxcells") ==
          AttributeGridNumbers{.folder = 1, .grid = 1});
    CHECK(AttributeGridNumbersOf("attributes/world31/terrain312.nxcells") ==
          AttributeGridNumbers{.folder = 31, .grid = 312});
    constexpr std::uint32_t kLargest = 4'294'967'295U;
    CHECK(AttributeGridNumbersOf(AttributeGridCacheName(0, kLargest)) ==
          AttributeGridNumbers{.folder = 0, .grid = kLargest});
    CHECK(AttributeGridNumbersOf(AttributeGridCacheName(kLargest, 0)) ==
          AttributeGridNumbers{.folder = kLargest, .grid = 0});

    for (const char* const path :
         {// A number that is missing, that starts with a 0 or a sign, or that does not fit in 32 bits.
          "attributes/world/terrain1.nxcells", "attributes/world1/terrain.nxcells",
          "attributes/world01/terrain1.nxcells", "attributes/world1/terrain01.nxcells",
          "attributes/world-1/terrain1.nxcells", "attributes/world1/terrain+1.nxcells",
          "attributes/world4294967296/terrain1.nxcells", "attributes/world1/terrain4294967296.nxcells",
          // Something before, between or after the parts of the name.
          "other/attributes/world1/terrain1.nxcells", "attributes/world1/more/terrain1.nxcells",
          "attributes/world1x/terrain1.nxcells", "attributes/world1/terrain1x.nxcells",
          "attributes/world1/terrain1.nxcells.new", "attributes/world1/terrain1",
          // The parts in another order, in capital letters, or of another kind of file.
          "/terrain1attributes/world1.nxcells", "attributes/World1/terrain1.nxcells",
          "attributes/world1/terrain1.NXCELLS", "heights/world1/terrain1.nxheight", "attributes/world", ""}) {
        CAPTURE(path);
        CHECK_FALSE(AttributeGridNumbersOf(path).has_value());
    }
}

TEST_CASE("[0003-CA-13] the names of the cache come from the names given, with the ASCII letters in small "
          "letters") {
    CHECK(ModelPathOf("Monster/Monster97").value() == "models/monster/monster97.nxmodel");
    CHECK(TextureFolderPathOf("Object1/Sub").value() == "textures/object1/sub");
    CHECK(ModelPathOf("Monster/M\xC3\x89").value() == "models/monster/m\xC3\x89.nxmodel");
}

TEST_CASE("a name that does not make a path of the cache is refused, with the reason") {
    CHECK(ModelPathOf("../m").error().message ==
          "the model models/../m.nxmodel has the part .. at its byte 7");
    CHECK(ModelPathOf("monster//m").error().message ==
          "the model models/monster//m.nxmodel has an empty part at its byte 15");
    CHECK(ModelPathOf("c:/m").error().message ==
          "the model models/c:/m.nxmodel has the character : at its byte 8");
    CHECK(TextureFolderPathOf("..").error().message ==
          "the folder of textures textures/.. has the part .. at its byte 9");
    CHECK(TextureFolderPathOf("player/").error().message ==
          "the folder of textures textures/player/ has an empty part at its byte 16");
}

TEST_CASE("the name of a model is its path in the cache without the folder of the models and the ending") {
    CHECK(ModelNameOf("models/monster/monster97.nxmodel") == "monster/monster97");
    CHECK(ModelNameOf(ModelPathOf("Player").value()) == "player");
}

TEST_CASE(
    "[0005-CA-11] the name that --model takes gives the path of the model, and the path gives it back") {
    CHECK(ModelPathOfName("monster/monster01", "--model").value() == "models/monster/monster01.nxmodel");
    CHECK(ModelPathOfName("Monster/M\xC3\x89", "the viewer").value() == "models/monster/m\xC3\x89.nxmodel");
    // The reason starts with what needs the name.
    CHECK(ModelPathOfName("", "--model").error().message ==
          "--model needs the name of a model, such as monster/monster01, not ''");
    CHECK(ModelPathOfName("monster/", "the viewer").error().message ==
          "the viewer needs the name of a model, such as monster/monster01, not 'monster/'");
    CHECK(ModelPathOfName("../m", "--model").error().message ==
          "--model needs the name of a model in the cache: the model models/../m.nxmodel has the part .. at "
          "its "
          "byte 7");

    // The other way: a path of the folder of the models, with the ending, gives the name back.
    for (const char* const name : {"monster/monster01", "player", "a/b/c", "m\xC3\x89/x.y"}) {
        CAPTURE(name);
        const std::string path = ModelPathOfName(name, "--model").value();
        CHECK(ModelNameOfPath(path) == std::optional<std::string_view>(name));
    }
    CHECK(ModelNameOfPath("models/Monster/M01.nxmodel") == std::optional<std::string_view>("Monster/M01"));
    // Paths that give no name that --model takes.
    for (const char* const path :
         {"models/.nxmodel", "models/monster/.nxmodel", "textures/monster/m.nxmodel", "models/monster/m.ktx2",
          "models/monster/m.nxmodel.new", "other/models/m.nxmodel", "models/../m.nxmodel",
          "models//m.nxmodel", "models/c:/m.nxmodel", ""}) {
        CAPTURE(path);
        CHECK_FALSE(ModelNameOfPath(path).has_value());
    }
}

TEST_CASE("the texture of a material is looked for in a folder by its name, with .ktx2 after it") {
    CHECK(TexturePathIn("textures/object1", "Tree01.JPG") == "textures/object1/tree01.jpg.ktx2");
    CHECK(TexturePathIn("textures/player", "skin_R.tga") == "textures/player/skin_r.tga.ktx2");
    // The texture that a model asks for is where the cache keeps it.
    CHECK(TexturePathIn(TextureFolderPathOf("Monster").value(), "Mon97.jpg") ==
          TextureCacheName("Monster/Mon97.jpg"));
}

TEST_CASE("[0004-CA-15] the folder of textures of a model is the one of its own folder") {
    CHECK(TextureFolderOfModel("Monster/Monster01") == "textures/monster");
    CHECK(TextureFolderOfModel("Item/Sub/Wing01") == "textures/item/sub");
    CHECK(TextureFolderOfModel("Player") == "textures");
    // The texture that the model asks for in its folder is where the cache keeps it.
    CHECK(TexturePathIn(TextureFolderOfModel("Monster/Monster01"), "Mon97.jpg") ==
          TextureCacheName("Monster/Mon97.jpg"));
    CHECK(TexturePathIn(TextureFolderOfModel("Player"), "skin.jpg") == TextureCacheName("skin.jpg"));
    CHECK(TextureFolderOfModel("Monster/Monster01") == TextureFolderPathOf("Monster").value());
}

TEST_CASE("[0004-CA-15] the texture of a material is looked for in each folder, in their order") {
    const std::vector<std::string> folders{"textures/other", "textures/monster"};
    CHECK(TexturePathsIn(folders, "Mon97.JPG") ==
          std::vector<std::string>{"textures/other/mon97.jpg.ktx2", "textures/monster/mon97.jpg.ktx2"});
    CHECK(TexturePathsIn(std::vector<std::string>{TextureFolderOfModel("monster/monster01")}, "skin.jpg") ==
          std::vector<std::string>{"textures/monster/skin.jpg.ktx2"});
    CHECK(TexturePathsIn(folders, "sub/x.jpg").empty());
    CHECK(TexturePathsIn(folders, "..").empty());
    CHECK(TexturePathsIn({}, "skin.jpg").empty());
}

TEST_CASE("a texture whose name would leave the folder is not looked for") {
    for (const char* const looked : {"a.jpg", "a b.tga", ".a", "...", "a..b.jpg"}) {
        CAPTURE(looked);
        CHECK(CanLookForTexture(looked));
    }
    for (const char* const left : {"sub/x.jpg", "sub\\x.jpg", "c:x.jpg", ".", ".."}) {
        CAPTURE(left);
        CHECK_FALSE(CanLookForTexture(left));
    }
}

} // namespace
