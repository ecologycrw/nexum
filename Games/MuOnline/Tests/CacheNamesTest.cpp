// The names of the cache of MU, which the importer writes and the game reads (decision 6 of the spec of slice
// 4): the paths of the models and of the textures, with the ASCII letters in small letters (the plan of slice
// 3, "Os nomes no cache"), and the names that the export and the game are given (CA-13 of slice 3). Which
// original file gives each name is tested with the importer (Tools/MuImport/Tests/CacheNamesTest.cpp).
#include <doctest/doctest.h>

#include <string>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"

namespace {

using mu::assets::CanLookForTexture;
using mu::assets::ModelCacheName;
using mu::assets::ModelNameOf;
using mu::assets::ModelPathOf;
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
