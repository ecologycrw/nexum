// The files that the importer opens and the names of their results in the cache (CA-11 of slice 3, the plan
// of slice 3, "Os nomes no cache"): only the three extensions, without case; the ASCII letters in small
// letters; and the names that two sources would give, which make both fail.
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "Mu/Assets/CacheNames.hpp"
#include "MuImport/App/CacheNames.hpp"
#include "MuImport/Convert/FileConversion.hpp"

namespace {

using muimport::app::CacheNameOf;
using muimport::app::ExtensionOf;
using muimport::app::SameNames;
using muimport::app::SourceKindOf;
using muimport::convert::SourceKind;

TEST_CASE("[0003-CA-11] only the models and the two textures are opened, by their extensions without case") {
    CHECK(SourceKindOf("Monster/Monster97.bmd") == SourceKind::Model);
    CHECK(SourceKindOf("Monster/Monster97.BMD") == SourceKind::Model);
    CHECK(SourceKindOf("a.Bmd") == SourceKind::Model);
    CHECK(SourceKindOf("Object1/tree.OZJ") == SourceKind::JpegTexture);
    CHECK(SourceKindOf("Object1/tree.ozj") == SourceKind::JpegTexture);
    CHECK(SourceKindOf("Interface/a.OZT") == SourceKind::TgaTexture);
    CHECK(SourceKindOf("Interface/a.oZt") == SourceKind::TgaTexture);

    for (const char* const other : {"Data.json", "readme.txt", "a.jpg", "a.tga", "a.ozb", "a.bmd.txt", "bmd",
                                    "a.bmdx", "a.bm", "Folder.bmd/a", "a.OZJ.", "a"}) {
        CAPTURE(other);
        CHECK(SourceKindOf(other) == std::nullopt);
    }
}

TEST_CASE("[0003-CA-11] the extension of a file is the one of the last part of its path, in small letters") {
    CHECK(ExtensionOf("Music/a.MP3") == "mp3");
    CHECK(ExtensionOf("a.b.TxT") == "txt");
    CHECK(ExtensionOf("Folder.bmd/a") == "");
    CHECK(ExtensionOf("a") == "");
    CHECK(ExtensionOf("a.") == "");
    CHECK(ExtensionOf(".ini") == "ini");
}

TEST_CASE("[0003-CA-11] the name in the cache keeps the folders, with the ASCII letters in small letters") {
    CHECK(CacheNameOf("Monster/Monster97.bmd", SourceKind::Model) == "models/monster/monster97.nxmodel");
    CHECK(CacheNameOf("Object1/Tree01.BMD", SourceKind::Model) == "models/object1/tree01.nxmodel");
    CHECK(CacheNameOf("Player.bmd", SourceKind::Model) == "models/player.nxmodel");
    CHECK(CacheNameOf("Item/Texture/Sword.OZJ", SourceKind::JpegTexture) ==
          "textures/item/texture/sword.jpg.ktx2");
    CHECK(CacheNameOf("Interface/Win.b.OZT", SourceKind::TgaTexture) == "textures/interface/win.b.tga.ktx2");

    // The same name with different kinds stays apart.
    CHECK(CacheNameOf("Monster/a.OZJ", SourceKind::JpegTexture) !=
          CacheNameOf("Monster/a.OZT", SourceKind::TgaTexture));

    // Only the ASCII letters change: the bytes of "Ç" and "é" in UTF-8 stay.
    CHECK(CacheNameOf("A\xC3\x87\xC3\xA9/B.bmd", SourceKind::Model) == "models/a\xC3\x87\xC3\xA9/b.nxmodel");
}

TEST_CASE("the name that a model keeps for its texture finds the result of the source of that texture") {
    // The models ask for .jpg and .tga, and the game looks for the texture by that name (Mu/Assets).
    CHECK(mu::assets::TexturePathIn("textures/monster", "Mon97.jpg") ==
          CacheNameOf("Monster/Mon97.OZJ", SourceKind::JpegTexture));
    CHECK(mu::assets::TexturePathIn("textures/monster", "Mon97.tga") ==
          CacheNameOf("Monster/Mon97.OZT", SourceKind::TgaTexture));
    CHECK(mu::assets::ModelPathOf("Monster/Mon97").value() ==
          CacheNameOf("Monster/Mon97.bmd", SourceKind::Model));
}

TEST_CASE("[0003-CA-11] the sources that would give the same name in the cache know each other") {
    const std::vector<std::string> names{"models/a.nxmodel",    "models/b.nxmodel", "models/a.nxmodel",
                                         "textures/a.jpg.ktx2", "models/a.nxmodel", "models/c.nxmodel",
                                         "models/c.nxmodel"};
    const std::vector<std::vector<std::size_t>> same = SameNames(names);
    REQUIRE(same.size() == names.size());
    CHECK(same[0] == std::vector<std::size_t>{2, 4});
    CHECK(same[1].empty());
    CHECK(same[2] == std::vector<std::size_t>{0, 4});
    CHECK(same[3].empty());
    CHECK(same[4] == std::vector<std::size_t>{0, 2});
    CHECK(same[5] == std::vector<std::size_t>{6});
    CHECK(same[6] == std::vector<std::size_t>{5});

    CHECK(SameNames(std::vector<std::string>{}).empty());
    CHECK(SameNames(std::vector<std::string>{"models/a.nxmodel"}) ==
          std::vector<std::vector<std::size_t>>(1));
}

} // namespace
