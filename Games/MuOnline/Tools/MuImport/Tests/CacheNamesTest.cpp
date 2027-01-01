// The files that the importer opens and the names of their results in the cache (CA-11 of slice 3, the plan
// of slice 3, "Os nomes no cache"): the models and the textures, by their extensions without case; the ASCII
// letters in small letters; and the names that two sources would give, which make both fail. Since slice 7,
// the heights of a map have their name in the cache, in every mode of their folder, and only
// World{N}/TerrainHeight.OZB right below the data folder is opened, with the kind of the mode of its folder
// (CA-06). And a .bmd or the .cws at the path of a profile is a data table, with no name in the cache; every
// other .bmd goes on as a model, every other .cws is opened without a profile, and the text files and the
// files that the spec of the tables leaves out are not opened (CA-07). Each .wav, .mp3 and .ogg is opened in
// any folder, with the kind of its extension and no name in the cache (CA-09). Since slice 8, only
// World{N}/EncTerrain{M}.att right below the data folder is opened among the .att, and its two numbers give
// its name in the cache (CA-08). Since slice 10, only World{N}/EncTerrain{N}.map, with the number of its
// folder, is opened among the .map, and that number gives its name in the cache (CA-12).
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "Mu/Assets/CacheNames.hpp"
#include "MuImport/App/CacheNames.hpp"
#include "MuImport/Convert/FileConversion.hpp"
#include "MuImport/Formats/Height/HeightFile.hpp"

namespace {

using muimport::app::AttributeFileNumbersOf;
using muimport::app::CacheNameOf;
using muimport::app::ExtensionOf;
using muimport::app::GroundFileNumberOf;
using muimport::app::SameNames;
using muimport::app::SourceKindOf;
using muimport::convert::SourceKind;
using muimport::formats::AttributeFileNumbers;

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

TEST_CASE("[0007-CA-06] the heights of a map are in the folder of the heights, in small letters, in every "
          "mode") {
    using muimport::convert::HeightKindOf;
    using muimport::formats::HeightMode;
    CHECK(CacheNameOf("World1/TerrainHeight.OZB", HeightKindOf(HeightMode::EightBits)) ==
          "heights/world1/terrainheight.nxheight");
    CHECK(CacheNameOf("World56/TerrainHeight.ozb", HeightKindOf(HeightMode::EightBitsTimesThree)) ==
          "heights/world56/terrainheight.nxheight");
    CHECK(CacheNameOf("world43/TERRAINHEIGHT.oZb", HeightKindOf(HeightMode::TwentyFourBits)) ==
          "heights/world43/terrainheight.nxheight");

    // The game asks for the same name (Mu/Assets), and a model with the same path stays apart.
    CHECK(CacheNameOf("World1/TerrainHeight.OZB", SourceKind::EightBitHeights) ==
          mu::assets::HeightFieldCacheName("World1/TerrainHeight"));
    CHECK(CacheNameOf("World1/TerrainHeight.OZB", SourceKind::EightBitHeights) !=
          CacheNameOf("World1/TerrainHeight.bmd", SourceKind::Model));
    // Two paths that differ only in the case of their letters give the same name, which the importer refuses.
    CHECK(SameNames(std::vector<std::string>{
              CacheNameOf("World1/TerrainHeight.OZB", SourceKind::EightBitHeights),
              CacheNameOf("world1/terrainheight.ozb", SourceKind::EightBitHeights)}) ==
          std::vector<std::vector<std::size_t>>{{1}, {0}});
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

TEST_CASE("[0007-CA-06] only the heights of a map right below the data folder are opened, with the kind of "
          "the mode of their folder, without case") {
    CHECK(SourceKindOf("World1/TerrainHeight.OZB") == SourceKind::EightBitHeights);
    CHECK(SourceKindOf("world2/terrainheight.ozb") == SourceKind::EightBitHeights);
    CHECK(SourceKindOf("World82/TerrainHeight.OZB") == SourceKind::EightBitHeights);
    CHECK(SourceKindOf("World56/TerrainHeight.OZB") == SourceKind::EightBitHeightsTimesThree);
    CHECK(SourceKindOf("WORLD56/TERRAINHEIGHT.OZB") == SourceKind::EightBitHeightsTimesThree);
    for (const std::string twentyFour :
         {"World43/TerrainHeight.OZB", "World64/TerrainHeight.ozb", "wOrLd67/tErRaInHeIgHt.OzB"}) {
        CAPTURE(twentyFour);
        CHECK(SourceKindOf(twentyFour) == SourceKind::TwentyFourBitHeights);
    }

    // Every other .OZB, and the same name with another extension, is not opened.
    for (const std::string other :
         {"TerrainHeight.OZB", "World1/TerrainLight.OZB", "World1/TerrainHeight1.OZB",
          "World1/Sub/TerrainHeight.OZB", "Maps/World1/TerrainHeight.OZB", "World/TerrainHeight.OZB",
          "World0/TerrainHeight.OZB", "World043/TerrainHeight.OZB", "World1a/TerrainHeight.OZB",
          "Worlds1/TerrainHeight.OZB", "Object1/TerrainHeight.OZB", "World1/TerrainHeight.OZB.txt",
          "World1/TerrainHeight.OZJ.OZB", "World1/TerrainHeight", "/TerrainHeight.OZB"}) {
        CAPTURE(other);
        CHECK(SourceKindOf(other) == std::nullopt);
    }
    // The same name with the extension of a texture is a texture.
    CHECK(SourceKindOf("World1/TerrainHeight.OZJ") == SourceKind::JpegTexture);
}

TEST_CASE("[0007-CA-07] a .bmd or the .cws at the path of a profile is a data table, without case, and every "
          "other .bmd is a model") {
    for (const std::string table :
         {"Gate.bmd", "GATE.BMD", "Local/Filter.bmd", "local/eng/skill_eng.BMD", "Local/Spn/Text_Spn.bmd",
          "Local/Por/Minimap/Minimap_World1_Por.bmd", "Local/Eng/MasterSkillTooltip_eng.bmd",
          "World74/CWScript74.cws", "world74/cwscript74.CWS"}) {
        CAPTURE(table);
        CHECK(SourceKindOf(table) == SourceKind::Table);
    }
    // Without a profile, a .bmd goes the way of today: the reading of a model tells a model from another
    // content.
    for (const std::string model :
         {"Local/Gate.bmd", "Data/Gate.bmd", "Gate1.bmd", "Local/Kor/Quest_Kor.bmd",
          "Local/Eng/Quest_Por.bmd", "Local/Por/MasterSkillTooltip_Por.bmd", "Local/Eng/Sub/Skill_Eng.bmd",
          "MapCharacters.bmd", "Monster/Monster97.bmd"}) {
        CAPTURE(model);
        CHECK(SourceKindOf(model) == SourceKind::Model);
    }
}

TEST_CASE("[0007-CA-07] every other .cws is opened without a profile, and the text files and the files that "
          "the spec of the tables leaves out are not opened") {
    for (const std::string script : {"World78/CWScript78.cws", "World74/CWScript78.cws", "CWScript74.cws",
                                     "World74/Sub/CWScript74.cws", "World74/CWScript74.bmd.cws", "a.CWS"}) {
        CAPTURE(script);
        CHECK(SourceKindOf(script) == SourceKind::ScriptWithoutProfile);
    }
    for (const std::string closed : {"Local/Eng/NpcName_Eng.txt", "InGameShopScript/Script.txt",
                                     "InGameShopBanner/Banner.txt", "Gameguard.csr", "Enc1.dat", "Dec2.dat",
                                     "World74/CWScript74.cws.txt", "Local/Eng/NpcName_Eng.bmd.txt"}) {
        CAPTURE(closed);
        CHECK(SourceKindOf(closed) == std::nullopt);
    }
}

TEST_CASE("[0007-CA-07] a table and a .cws without a profile have no name in the cache, and are never the "
          "same as another file") {
    CHECK(CacheNameOf("Gate.bmd", SourceKind::Table).empty());
    CHECK(CacheNameOf("World74/CWScript74.cws", SourceKind::Table).empty());
    CHECK(CacheNameOf("World78/CWScript78.cws", SourceKind::ScriptWithoutProfile).empty());

    const std::vector<std::string> names{"", "models/a.nxmodel", "", "models/a.nxmodel", ""};
    const std::vector<std::vector<std::size_t>> same = SameNames(names);
    REQUIRE(same.size() == names.size());
    CHECK(same[0].empty());
    CHECK(same[1] == std::vector<std::size_t>{3});
    CHECK(same[2].empty());
    CHECK(same[3] == std::vector<std::size_t>{1});
    CHECK(same[4].empty());
}

TEST_CASE("[0007-CA-09] each .wav, .mp3 and .ogg is opened in any folder, without case, with the kind of its "
          "extension, and has no name in the cache") {
    for (const std::string wav : {"Sound/Step.wav", "SOUND/STEP.WAV", "a.Wav", "Sound/Monster/Deep/x.wav"}) {
        CAPTURE(wav);
        CHECK(SourceKindOf(wav) == SourceKind::WavAudio);
        CHECK(CacheNameOf(wav, SourceKind::WavAudio).empty());
    }
    for (const std::string mp3 : {"Music/Theme.mp3", "Music/Theme.MP3", "a.Mp3", "Data/Music/x.mp3"}) {
        CAPTURE(mp3);
        CHECK(SourceKindOf(mp3) == SourceKind::Mp3Audio);
        CHECK(CacheNameOf(mp3, SourceKind::Mp3Audio).empty());
    }
    for (const std::string ogg : {"Music/Theme.ogg", "Music/Theme.OGG", "a.oGg", "Sound/x.wav.ogg"}) {
        CAPTURE(ogg);
        CHECK(SourceKindOf(ogg) == SourceKind::OggAudio);
        CHECK(CacheNameOf(ogg, SourceKind::OggAudio).empty());
    }
    // Other audio formats, and the names that only look like an audio file, are not opened.
    for (const std::string other :
         {"Music/Theme.wma", "Sound/a.mid", "a.oga", "a.wave", "a.mp3.txt", "Sound.wav/a", "wav", "a.wav."}) {
        CAPTURE(other);
        CHECK(SourceKindOf(other) == std::nullopt);
    }
}

TEST_CASE("[0007-CA-09] the extension of each kind of audio file gives that kind back, and no other kind has "
          "one") {
    using muimport::convert::AudioExtensionOf;
    using muimport::convert::AudioKindOfExtension;
    for (const SourceKind kind : {SourceKind::WavAudio, SourceKind::Mp3Audio, SourceKind::OggAudio}) {
        const auto extension = AudioExtensionOf(kind);
        REQUIRE(extension.has_value());
        CHECK(AudioKindOfExtension(*extension) == kind);
    }
    CHECK(AudioExtensionOf(SourceKind::WavAudio) == "wav");
    CHECK(AudioExtensionOf(SourceKind::Mp3Audio) == "mp3");
    CHECK(AudioExtensionOf(SourceKind::OggAudio) == "ogg");
    for (const SourceKind kind :
         {SourceKind::Model, SourceKind::JpegTexture, SourceKind::TgaTexture, SourceKind::EightBitHeights,
          SourceKind::EightBitHeightsTimesThree, SourceKind::TwentyFourBitHeights, SourceKind::Attributes,
          SourceKind::Ground, SourceKind::Table, SourceKind::ScriptWithoutProfile}) {
        CHECK(AudioExtensionOf(kind) == std::nullopt);
    }
    // The extension is the one that ExtensionOf gives, in small letters.
    CHECK(AudioKindOfExtension("WAV") == std::nullopt);
    CHECK(AudioKindOfExtension("") == std::nullopt);
}

TEST_CASE("[0008-CA-08] only the attributes of a map right below the data folder are opened among the .att, "
          "without case, with the numbers of their folder and of their file") {
    struct Example {
        std::string path;
        std::uint32_t folder;
        std::uint32_t file;
    };
    for (const Example& opened : {
             Example{.path = "World1/EncTerrain1.att", .folder = 1, .file = 1},
             Example{.path = "world82/encterrain82.ATT", .folder = 82, .file = 82},
             Example{.path = "WORLD10/ENCTERRAIN10.Att", .folder = 10, .file = 10},
             // The grid of a state of a map, whose number is not the one of its folder.
             Example{.path = "World31/EncTerrain311.att", .folder = 31, .file = 311},
             Example{.path = "World4294967295/EncTerrain4294967295.att",
                     .folder = 4'294'967'295U,
                     .file = 4'294'967'295U},
         }) {
        CAPTURE(opened.path);
        CHECK(AttributeFileNumbersOf(opened.path) ==
              AttributeFileNumbers{.folder = opened.folder, .file = opened.file});
        CHECK(SourceKindOf(opened.path) == SourceKind::Attributes);
    }

    // Every other .att is not opened, the copy of the server and the files that the game does not read
    // included.
    for (const std::string other : {"EncTerrain1.att",
                                    "/EncTerrain1.att",
                                    "World1/EncTerrain1_SERVER.att",
                                    "World1/Terrain.att",
                                    "World1/Terrain1.att",
                                    "World1/EncTerrain.att",
                                    "World1/EncTerrain1a.att",
                                    "World1/EncTerrain1.att.att",
                                    "World1/EncTerrain1 .att",
                                    "World1/Sub/EncTerrain1.att",
                                    "Data/World1/EncTerrain1.att",
                                    "World/EncTerrain1.att",
                                    "World1a/EncTerrain1.att",
                                    "Worlds1/EncTerrain1.att",
                                    "Object1/EncTerrain1.att",
                                    "World-1/EncTerrain1.att",
                                    "World+1/EncTerrain1.att",
                                    "World 1/EncTerrain1.att",
                                    "World1/EncTerrain-1.att",
                                    "a.att",
                                    ".att"}) {
        CAPTURE(other);
        CHECK(AttributeFileNumbersOf(other) == std::nullopt);
        CHECK(SourceKindOf(other) == std::nullopt);
    }
    // Nor is a number with a 0 in front, nor one that does not fit in 32 bits, in the folder or in the file.
    for (const std::string number :
         {"0", "01", "001", "4294967296", "4294967297", "18446744073709551617", "99999999999999999999999"}) {
        CAPTURE(number);
        CHECK(SourceKindOf("World" + number + "/EncTerrain1.att") == std::nullopt);
        CHECK(SourceKindOf("World1/EncTerrain" + number + ".att") == std::nullopt);
    }
    // The same name with another extension is not opened, or is what its extension says.
    CHECK(SourceKindOf("World1/EncTerrain1") == std::nullopt);
    CHECK(AttributeFileNumbersOf("World1/EncTerrain1.map") == std::nullopt);
    CHECK(SourceKindOf("World1/EncTerrain1.map") == SourceKind::Ground);
    CHECK(SourceKindOf("World1/EncTerrain1.att.txt") == std::nullopt);
    CHECK(SourceKindOf("World1/EncTerrain1.OZJ") == SourceKind::JpegTexture);
}

TEST_CASE("[0008-CA-08] the attributes of a map have their name in the cache from the two numbers, the same "
          "that the game asks for") {
    CHECK(CacheNameOf("World1/EncTerrain1.att", SourceKind::Attributes) ==
          "attributes/world1/terrain1.nxcells");
    CHECK(CacheNameOf("WORLD31/encterrain311.ATT", SourceKind::Attributes) ==
          "attributes/world31/terrain311.nxcells");
    CHECK(CacheNameOf("World31/EncTerrain311.att", SourceKind::Attributes) ==
          mu::assets::AttributeGridCacheName(31, 311));
    // Two paths that differ only in the case of their letters give the same name, which the importer refuses,
    // and the numbers do not run together.
    CHECK(
        SameNames(std::vector<std::string>{CacheNameOf("World1/EncTerrain1.att", SourceKind::Attributes),
                                           CacheNameOf("World1/EncTerrain11.att", SourceKind::Attributes),
                                           CacheNameOf("world1/encterrain1.att", SourceKind::Attributes),
                                           CacheNameOf("World11/EncTerrain1.att", SourceKind::Attributes)}) ==
        std::vector<std::vector<std::size_t>>{{2}, {}, {0}, {}});
}

TEST_CASE("[0010-CA-12] only the ground of a map with the number of its folder, right below the data folder, "
          "is opened among the .map, without case") {
    struct Example {
        std::string path;
        std::uint32_t number;
    };
    for (const Example& opened : {
             Example{.path = "World1/EncTerrain1.map", .number = 1},
             Example{.path = "world82/encterrain82.MAP", .number = 82},
             Example{.path = "WORLD10/ENCTERRAIN10.Map", .number = 10},
             Example{.path = "World4294967295/EncTerrain4294967295.map", .number = 4'294'967'295U},
         }) {
        CAPTURE(opened.path);
        CHECK(GroundFileNumberOf(opened.path) == opened.number);
        CHECK(SourceKindOf(opened.path) == SourceKind::Ground);
    }

    // Every other .map is not opened: the ones with the number of another map, a state of a map included,
    // the ones with another name, and the ones in another place.
    for (const std::string other : {"World1/EncTerrain2.map",
                                    "World1/EncTerrain11.map",
                                    "World11/EncTerrain1.map",
                                    "World40/EncTerrain401.map",
                                    "World1/EncTerrainTest1.map",
                                    "World1/EncTerrain1_SERVER.map",
                                    "World1/Terrain.map",
                                    "World1/Terrain1.map",
                                    "World1/EncTerrain.map",
                                    "World1/EncTerrain1a.map",
                                    "World1/EncTerrain1.map.map",
                                    "World1/EncTerrain1 .map",
                                    "World1/Sub/EncTerrain1.map",
                                    "Data/World1/EncTerrain1.map",
                                    "World/EncTerrain.map",
                                    "World-1/EncTerrain-1.map",
                                    "World+1/EncTerrain+1.map",
                                    "EncTerrain1.map",
                                    "/EncTerrain1.map",
                                    "a.map",
                                    ".map"}) {
        CAPTURE(other);
        CHECK(GroundFileNumberOf(other) == std::nullopt);
        CHECK(SourceKindOf(other) == std::nullopt);
    }
    // Nor is the same number in both places when the game would not write it so, or when it does not fit in
    // 32 bits: the second one is 1 in its 32 lowest bits.
    for (const std::string number : {"0", "01", "001", "4294967296", "4294967297", "18446744073709551617"}) {
        CAPTURE(number);
        CHECK(SourceKindOf("World" + number + "/EncTerrain" + number + ".map") == std::nullopt);
        CHECK(SourceKindOf("World1/EncTerrain" + number + ".map") == std::nullopt);
        CHECK(SourceKindOf("World" + number + "/EncTerrain1.map") == std::nullopt);
    }
    // The ground is not taken for the attributes, nor they for it.
    CHECK(GroundFileNumberOf("World1/EncTerrain1.att") == std::nullopt);
    CHECK(SourceKindOf("World1/EncTerrain1.map.txt") == std::nullopt);
}

TEST_CASE(
    "[0010-CA-12] the ground of a map has its name in the cache from its number, the same that the game "
    "asks for") {
    CHECK(CacheNameOf("World1/EncTerrain1.map", SourceKind::Ground) == "ground/world1.nxtiles");
    CHECK(CacheNameOf("WORLD31/encterrain31.MAP", SourceKind::Ground) == "ground/world31.nxtiles");
    CHECK(CacheNameOf("World31/EncTerrain31.map", SourceKind::Ground) == mu::assets::GroundGridCacheName(31));
    // Two paths that differ only in the case of their letters give the same name, which the importer refuses,
    // and the attributes of the same map stay apart.
    CHECK(
        SameNames(std::vector<std::string>{CacheNameOf("World1/EncTerrain1.map", SourceKind::Ground),
                                           CacheNameOf("World11/EncTerrain11.map", SourceKind::Ground),
                                           CacheNameOf("world1/encterrain1.map", SourceKind::Ground),
                                           CacheNameOf("World1/EncTerrain1.att", SourceKind::Attributes)}) ==
        std::vector<std::vector<std::size_t>>{{2}, {}, {0}, {}});
}

} // namespace
