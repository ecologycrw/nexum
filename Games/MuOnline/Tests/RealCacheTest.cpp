// The real cache of MU against the knowledge center (CA-14 of slice 6 and CA-08 of slice 9). The test runs
// only on the computer of the developer, with the cache that muimport made from the files of the game, whose
// folder NEXUM_REAL_CACHE names. Without the variable, as in the CI, each test writes that it is skipped, and
// CTest reports the program as skipped, never as passed (SKIP_REGULAR_EXPRESSION in CMakeLists.txt). The
// models are read through the VFS, as the viewer reads them, and only from the cache (INV-08): nothing of the
// files of the game, nor the path of the cache, is in the repository (INV-17).
//
// What is compared in the models, with the numbers that the spec of the animations of the knowledge center
// measured on the files of the game (sections 3.3, 8.2, 8.3, 8.5, 9 and 9.1; the plan of slice 6, "Fontes da
// central usadas"), written here apart from the data file:
// - the 90 parts of the 18 forms of the data file of the repository: each is in the cache, with the bones,
//   the empty bones, the meshes and the vertices and the triangles of each mesh of the table of section 9.1,
//   and a single action of a single key, without the lock of the root;
// - the bones that the parts use, against player/player: the bones 0 to 50 have the same names and the same
//   parents; each part fits its skeleton, as the viewer checks it (Engine/Animation, CheckPartFits); and the
//   largest bone that a vertex or a normal uses is 49 in the pants of eight forms, and at most 48 in the
//   others;
// - player/player itself: 60 bones, with the empty ones where section 9 says, 284 actions and no mesh, and
//   the keys and the lock of the actions of the player of the data file (sections 3.3 and 8.5);
// - the body of the Skeleton, skill/skeleton01: 56 bones, 10 of them empty, a single action of a single key,
//   one mesh with its vertices and triangles (sections 8.2 and 9), the bones 0 to 50 of player/player, which
//   it fits, and 39 as the largest bone that it uses;
// - the 17 monster models of the data file: 7 actions, with the keys of the table of section 8.3
//   (MonsterActionsTable.hpp), and the lock of the root only in the action 2.
//
// The cache keeps one vertex for each combination of a vertex, a normal and a UV of the source
// (docs/modules/muimport.md), so the vertices of the knowledge center are counted as the different places of
// a mesh: each position with its bone. That is the count of the source when each of its vertices is used by
// a corner and no two of them are at the same place on the same bone.
//
// And, on the attribute grid of Lorencia, the walk of 39 cells that the knowledge center measured with the
// original client: the three requests that it sent (the plan of slice 9, "A busca do caminho").
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "MonsterActionsTable.hpp"
#include "Mu/Assets/CacheNames.hpp"
#include "Mu/Characters/CharactersData.hpp"
#include "Mu/Rules/ClickPath.hpp"
#include "Mu/World/MapFolders.hpp"
#include "Nexum/Animation/PartFit.hpp"
#include "Nexum/AssetLoading/FolderSource.hpp"
#include "Nexum/AssetLoading/ModelLoader.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Assets/CellField.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Movement/PathFinder.hpp"
#include "Nexum/Platform/EnvironmentPath.hpp"
#include "RepositoryCharacters.hpp"

using monster_actions_table::kLockedAction;
using monster_actions_table::MonsterRow;
using monster_actions_table::RowOf;
using mu::characters::BodyPart;
using mu::characters::CharactersData;
using mu::characters::kBodyPartCount;
using mu::characters::kMonsterActionCount;
using nexum::assets::Model;
using nexum::assets::ModelBone;
using nexum::assets::ModelMesh;
using nexum::assets::Vfs;
using nexum::gridrpg::GridCell;
using repository_characters::RepositoryData;

namespace {

// The variable that names the folder of the real cache.
constexpr const char* kRealCacheVariable = "NEXUM_REAL_CACHE";

// The bones 0 to 50 of the parts and of the body of the Skeleton have the names and the parents of those of
// player/player (sections 9 and 9.1).
constexpr std::size_t kSharedBones = 51;

// The cache that NEXUM_REAL_CACHE names, mounted in a VFS as the viewer mounts it.
struct RealCache {
    // The variable names a folder.
    bool named = false;
    // Why the folder could not be mounted as a cache; empty when it was.
    std::string failure;
    Vfs vfs;
};

[[nodiscard]] RealCache OpenRealCache() {
    RealCache cache;
    const std::optional<std::filesystem::path> folder = nexum::platform::EnvironmentPath(kRealCacheVariable);
    if (!folder) {
        return cache;
    }
    cache.named = true;
    auto source = nexum::asset_loading::FolderSource::Open(*folder);
    if (!source) {
        cache.failure = std::string("could not open the folder that ") + kRealCacheVariable +
                        " names: " + source.error().message;
        return cache;
    }
    if (auto mounted = cache.vfs.Mount(std::move(*source), 0); !mounted) {
        cache.failure = std::string("could not mount the folder that ") + kRealCacheVariable +
                        " names: " + mounted.error().message;
        return cache;
    }
    // Only a cache that muimport made has its index.
    if (auto found = cache.vfs.Find(nexum::assets::kCacheIndexName); !found) {
        cache.failure = std::string("the folder that ") + kRealCacheVariable +
                        " names is not a cache made by muimport: " + found.error().message;
    }
    return cache;
}

// The VFS of the real cache, opened once for all the tests; or nothing, after writing that the test is
// skipped, when NEXUM_REAL_CACHE names no folder. A folder that is not a cache fails the test.
[[nodiscard]] const Vfs* RealCacheOrSkip() {
    static const RealCache cache = OpenRealCache();
    if (!cache.named) {
        std::fputs("skipped: NEXUM_REAL_CACHE does not name the folder of a cache made by muimport\n",
                   stdout);
        return nullptr;
    }
    REQUIRE_MESSAGE(cache.failure.empty(), cache.failure);
    return &cache.vfs;
}

// The model `name` of the cache, as ModelPathOf names it, read through the VFS.
[[nodiscard]] Model ReadModel(const Vfs& vfs, std::string_view name) {
    const auto path = mu::assets::ModelPathOf(name);
    REQUIRE_MESSAGE(path.has_value(), name, " does not make a path of the cache");
    const auto bytes = vfs.Read(*path, nexum::asset_loading::kLargestModelFile);
    REQUIRE_MESSAGE(bytes.has_value(), "the real cache has no model ", name, ": ",
                    (bytes ? std::string() : bytes.error().message));
    auto model = nexum::assets::ParseModel(*bytes);
    REQUIRE_MESSAGE(model.has_value(), "the model ", name,
                    " of the real cache is not valid: ", (model ? std::string() : model.error().message));
    return std::move(*model);
}

// The vertices and the triangles of a mesh, as the knowledge center counts them.
struct MeshCount {
    std::size_t vertices = 0;
    std::size_t triangles = 0;
};

// The vertices of the source of a mesh: its different places, each position with its bone.
[[nodiscard]] std::size_t PlacesOf(const ModelMesh& mesh) {
    std::vector<std::tuple<std::uint16_t, float, float, float>> places;
    places.reserve(mesh.vertices.size());
    for (const auto& vertex : mesh.vertices) {
        places.emplace_back(vertex.positionBone, vertex.position.x, vertex.position.y, vertex.position.z);
    }
    std::ranges::sort(places);
    const auto repeated = std::ranges::unique(places);
    return places.size() - repeated.size();
}

// The count of each mesh of a model, in the order of the file.
[[nodiscard]] std::vector<MeshCount> CountsOf(const Model& model) {
    std::vector<MeshCount> counts;
    for (const ModelMesh& mesh : model.meshes) {
        counts.push_back({.vertices = PlacesOf(mesh), .triangles = mesh.indices.size() / 3});
    }
    return counts;
}

[[nodiscard]] std::size_t EmptyBonesOf(const Model& model) {
    return static_cast<std::size_t>(std::ranges::count_if(model.bones, &ModelBone::empty));
}

// The largest bone that the position or the normal of a vertex of the model uses.
[[nodiscard]] std::uint16_t LargestUsedBoneOf(const Model& model) {
    std::uint16_t largest = 0;
    for (const ModelMesh& mesh : model.meshes) {
        for (const auto& vertex : mesh.vertices) {
            largest = std::max({largest, vertex.positionBone, vertex.normalBone});
        }
    }
    return largest;
}

// The bones 0 to 50 of a part have the names and the parents of those of player/player, and the part fits
// its skeleton as the viewer checks it.
void CheckBonesAgainstPlayer(std::string_view name, const Model& part, const Model& player) {
    REQUIRE(part.bones.size() >= kSharedBones);
    REQUIRE(player.bones.size() >= kSharedBones);
    for (std::size_t bone = 0; bone < kSharedBones; ++bone) {
        CAPTURE(bone);
        CHECK(part.bones[bone].name == player.bones[bone].name);
        CHECK(part.bones[bone].parent == player.bones[bone].parent);
    }
    const auto fits = nexum::animation::CheckPartFits(name, part, player.bones);
    CHECK_MESSAGE(fits.has_value(), (fits ? std::string() : fits.error().message));
}

// A single action of a single key, without the lock of the root.
void CheckSingleKey(const Model& model) {
    REQUIRE(model.clips.size() == 1);
    CHECK(model.clips[0].keyCount == 1);
    CHECK_FALSE(model.clips[0].lockRootXY);
}

// A row of the table of section 9.1: a form by the suffix of the names of its parts, its bones and its empty
// bones, and the meshes of each part in the order of BodyPart, each with its vertices and triangles in the
// order of the file. A part has 1 or 2 meshes.
struct PartMeshes {
    std::size_t count = 1;
    std::array<MeshCount, 2> meshes{};
};

struct FormRow {
    std::string_view suffix;
    std::size_t bones = 0;
    std::size_t emptyBones = 0;
    std::array<PartMeshes, kBodyPartCount> parts{};
};

[[nodiscard]] constexpr PartMeshes One(std::size_t vertices, std::size_t triangles) {
    return {.count = 1, .meshes = {{{vertices, triangles}, {}}}};
}

[[nodiscard]] constexpr PartMeshes Two(MeshCount first, MeshCount second) {
    return {.count = 2, .meshes = {{first, second}}};
}

// The 18 forms of section 9.1, in its order: 56 bones, 10 of them empty, in the forms 01 to 04, and 51, 6 of
// them empty, in the others.
constexpr std::array<FormRow, 18> kFormRows{{
    {"01", 56, 10, {{One(68, 114), One(92, 150), One(71, 120), One(72, 130), One(70, 126)}}},
    {"02", 56, 10, {{One(81, 119), One(70, 120), One(61, 102), One(72, 130), One(70, 126)}}},
    {"03", 56, 10, {{One(75, 132), One(70, 120), One(67, 110), One(72, 130), One(60, 106)}}},
    {"04", 56, 10, {{One(99, 158), One(92, 150), One(57, 92), One(72, 130), One(72, 136)}}},
    {"05", 51, 6, {{Two({75, 113}, {42, 64}), One(204, 266), One(65, 114), One(106, 184), One(94, 172)}}},
    {"06", 51, 6, {{Two({230, 460}, {33, 46}), One(226, 410), One(228, 382), One(184, 376), One(102, 186)}}},
    {"07", 51, 6, {{Two({55, 86}, {144, 240}), One(112, 200), One(123, 202), One(72, 130), One(88, 154)}}},
    {"201", 51, 6, {{One(68, 114), One(92, 150), One(71, 120), One(72, 130), One(90, 214)}}},
    {"202", 51, 6, {{One(80, 118), One(70, 120), One(61, 102), One(72, 130), One(70, 114)}}},
    {"203", 51, 6, {{One(85, 152), One(70, 120), One(67, 110), One(72, 130), One(80, 126)}}},
    {"206",
     51,
     6,
     {{Two({162, 288}, {108, 174}), One(301, 570), One(180, 296), Two({24, 32}, {104, 192}), One(168, 316)}}},
    {"301", 51, 6, {{One(99, 169), One(90, 146), One(55, 94), One(72, 130), One(75, 126)}}},
    {"302", 51, 6, {{One(280, 313), One(70, 120), One(61, 102), One(72, 130), One(70, 126)}}},
    {"303", 51, 6, {{One(85, 152), One(70, 120), One(67, 110), One(72, 130), One(80, 126)}}},
    {"304", 51, 6, {{One(89, 157), One(139, 228), One(74, 144), One(112, 216), One(106, 204)}}},
    {"305",
     51,
     6,
     {{Two({130, 184}, {82, 106}), One(186, 254), One(121, 202), One(106, 178), One(144, 260)}}},
    {"306", 51, 6, {{Two({232, 456}, {33, 46}), One(289, 526), One(178, 282), One(171, 324), One(122, 236)}}},
    {"307",
     51,
     6,
     {{Two({55, 86}, {144, 240}), Two({112, 200}, {72, 128}), Two({167, 262}, {63, 110}),
       Two({170, 300}, {72, 130}), Two({64, 114}, {152, 256})}}},
}};

// The forms whose pants use the bone 49, the largest that a part uses; no other part goes above the 48
// (section 9.1, corrected by the knowledge center on 2026-12-19, in its commits 6837988 and 39c1b9f, after
// this test found the bone 49 in the pants of the Blade Knight, 202: the list had 7 and left out the 202; the
// finding knowledge/render/2026-12-19-osso-49-na-calca-do-blade-knight.md).
constexpr std::array<std::string_view, 8> kPantsWithBone49{"01",  "03",  "201", "202",
                                                           "203", "206", "303", "306"};
constexpr std::uint16_t kLargestPartBone = 49;

// The name of a part in the cache: <part>class<suffix>, in the folder of the player, with the parts Helm (the
// head), Armor, Pant, Glove and Boot (section 9), in small letters, as the cache keeps them.
constexpr std::array<std::string_view, kBodyPartCount> kPartWords{"helm", "armor", "pant", "glove", "boot"};

[[nodiscard]] std::string PartName(BodyPart part, std::string_view suffix) {
    std::string name = "player/";
    name += kPartWords[static_cast<std::size_t>(part)];
    name += "class";
    name += suffix;
    return name;
}

// The form of the data file whose head is the part of the suffix, or none.
[[nodiscard]] const mu::characters::ClassForm* FormOf(const CharactersData& data, std::string_view suffix) {
    const std::string head = PartName(BodyPart::Head, suffix);
    for (const auto& characterClass : data.classes) {
        for (const auto& form : characterClass.forms) {
            if (form.parts[static_cast<std::size_t>(BodyPart::Head)] == head) {
                return &form;
            }
        }
    }
    return nullptr;
}

// One part of a form against its row of section 9.1 and player/player.
void CheckPart(const Vfs& vfs, const FormRow& row, BodyPart part, const Model& player) {
    const std::string name = PartName(part, row.suffix);
    CAPTURE(name);
    const Model model = ReadModel(vfs, name);
    CHECK(model.bones.size() == row.bones);
    CHECK(EmptyBonesOf(model) == row.emptyBones);
    CheckSingleKey(model);
    const PartMeshes& expected = row.parts[static_cast<std::size_t>(part)];
    const std::vector<MeshCount> counts = CountsOf(model);
    REQUIRE(counts.size() == expected.count);
    for (std::size_t mesh = 0; mesh < counts.size(); ++mesh) {
        CAPTURE(mesh);
        CHECK(counts[mesh].vertices == expected.meshes[mesh].vertices);
        CHECK(counts[mesh].triangles == expected.meshes[mesh].triangles);
    }
    CheckBonesAgainstPlayer(name, model, player);
    const bool hasBone49 =
        part == BodyPart::Pants && std::ranges::find(kPantsWithBone49, row.suffix) != kPantsWithBone49.end();
    const std::uint16_t largest = LargestUsedBoneOf(model);
    if (hasBone49) {
        CHECK(largest == kLargestPartBone);
    } else {
        CHECK(largest < kLargestPartBone);
    }
}

// How the actions of the player of the data file are in player/player: the keys (N) of sections 3.3 and
// 8.5, and whether the action locks the root, where the knowledge center says it: in the table of section
// 3.3, in the walk and the run of the Skeleton ("com trava") and in the actions of the player that stop at
// the end, which do not lock it (section 8.5). Of the stand (4) and the attacks (39 and 40) of the Skeleton,
// the knowledge center gives only the keys.
enum class RootLock : std::uint8_t { Locked, Free, NotGiven };

struct PlayerActionKeys {
    std::uint16_t action = 0;
    std::uint16_t keys = 0;
    RootLock lock = RootLock::NotGiven;
};

constexpr std::array<PlayerActionKeys, 16> kPlayerActionKeys{{
    // Section 3.3: the stands, the walks, the run, the punch, the shock and the death of the classes.
    {1, 6, RootLock::Free},
    {2, 6, RootLock::Locked},
    {3, 8, RootLock::Free},
    {283, 7, RootLock::Free},
    {15, 7, RootLock::Locked},
    {16, 7, RootLock::Locked},
    {25, 7, RootLock::Locked},
    {38, 7, RootLock::Free},
    {230, 7, RootLock::Free},
    {231, 30, RootLock::Free},
    // Section 8.5: the actions of the player that only the Skeleton plays.
    {4, 7, RootLock::NotGiven},
    {17, 7, RootLock::Locked},
    {26, 7, RootLock::Locked},
    {39, 7, RootLock::NotGiven},
    {40, 7, RootLock::NotGiven},
    {229, 12, RootLock::Free},
}};

// player/player (sections 3.3 and 9): 60 bones, the empty ones at these places, 284 actions and no mesh.
constexpr std::size_t kPlayerBones = 60;
constexpr std::array<std::size_t, 10> kPlayerEmptyBones{9, 16, 21, 24, 32, 41, 56, 57, 58, 59};
constexpr std::size_t kPlayerActions = 284;

// The body of the Skeleton (sections 8.2 and 9).
constexpr std::size_t kSkeletonBones = 56;
constexpr std::size_t kSkeletonEmptyBones = 10;
constexpr MeshCount kSkeletonMesh{273, 486};
constexpr std::uint16_t kSkeletonLargestBone = 39;

[[nodiscard]] Model ReadPlayer(const Vfs& vfs, const CharactersData& data) {
    CHECK(data.player.model == "player/player");
    return ReadModel(vfs, data.player.model);
}

// The ground of a map of the server, from its attribute grid in the cache.
[[nodiscard]] mu::rules::WalkGround ReadGround(const Vfs& vfs, std::uint16_t map) {
    constexpr std::uint32_t kUsualGrid = 1;
    constexpr std::size_t kMapSide = 256;
    const std::string path = mu::assets::AttributeGridCacheName(mu::world::MapFolderOf(map), kUsualGrid);
    const auto bytes = vfs.Read(path, nexum::assets::kCellFieldHeaderSize + (kMapSide * kMapSide));
    REQUIRE_MESSAGE(bytes.has_value(), "the real cache has no grid ", path, ": ",
                    (bytes ? std::string() : bytes.error().message));
    auto field = nexum::assets::ParseCellField(*bytes);
    REQUIRE_MESSAGE(field.has_value(), "the grid ", path,
                    " of the real cache is not valid: ", (field ? std::string() : field.error().message));
    auto grid =
        nexum::gridrpg::AttributeGrid::FromValues(field->columns, field->rows, std::move(field->cells));
    REQUIRE(grid.has_value());
    return mu::rules::WalkGround(*std::move(grid));
}

// A request of the walk of 39 cells in Lorencia, as the original client sent it.
struct MeasuredRequest {
    GridCell origin;
    std::size_t steps = 0;
    GridCell end;
};

constexpr std::array<MeasuredRequest, 3> kLorenciaWalk{{
    {.origin = {.x = 134, .y = 151}, .steps = 13, .end = {.x = 134, .y = 138}},
    {.origin = {.x = 134, .y = 137}, .steps = 13, .end = {.x = 134, .y = 124}},
    {.origin = {.x = 134, .y = 123}, .steps = 11, .end = {.x = 132, .y = 112}},
}};
constexpr GridCell kLorenciaTarget{.x = 132, .y = 112};

} // namespace

TEST_CASE("[0006-CA-14] player/player of the real cache has the bones, the actions and the keys of the "
          "actions of the player of the knowledge center") {
    const Vfs* vfs = RealCacheOrSkip();
    if (vfs == nullptr) {
        return;
    }
    const CharactersData data = RepositoryData();
    const Model player = ReadPlayer(*vfs, data);
    CHECK(player.bones.size() == kPlayerBones);
    std::vector<std::size_t> empty;
    for (std::size_t bone = 0; bone < player.bones.size(); ++bone) {
        if (player.bones[bone].empty) {
            empty.push_back(bone);
        }
    }
    CHECK(std::ranges::equal(empty, kPlayerEmptyBones));
    CHECK(player.meshes.empty());
    REQUIRE(player.clips.size() == kPlayerActions);

    // Each action of the player of the data file has a row, and each row is an action of the data file.
    CHECK(data.playerActions.size() == kPlayerActionKeys.size());
    for (const auto& action : data.playerActions) {
        CAPTURE(action.action);
        const auto row = std::ranges::find(kPlayerActionKeys, action.action, &PlayerActionKeys::action);
        REQUIRE(row != kPlayerActionKeys.end());
        const auto& clip = player.clips[action.action];
        CHECK(clip.keyCount == row->keys);
        if (row->lock != RootLock::NotGiven) {
            CHECK(clip.lockRootXY == (row->lock == RootLock::Locked));
        }
    }
}

TEST_CASE("[0006-CA-14] the 90 parts of the 18 forms of the data file are in the real cache with the bones, "
          "the vertices and the triangles of the knowledge center, and fit player/player") {
    const Vfs* vfs = RealCacheOrSkip();
    if (vfs == nullptr) {
        return;
    }
    const CharactersData data = RepositoryData();
    const Model player = ReadPlayer(*vfs, data);
    std::size_t forms = 0;
    for (const auto& characterClass : data.classes) {
        forms += characterClass.forms.size();
    }
    CHECK(forms == kFormRows.size());

    std::size_t parts = 0;
    for (const FormRow& row : kFormRows) {
        CAPTURE(row.suffix);
        // The data file names the 5 parts of the form as section 9 does.
        const mu::characters::ClassForm* form = FormOf(data, row.suffix);
        REQUIRE(form != nullptr);
        CAPTURE(form->name);
        for (std::size_t part = 0; part < kBodyPartCount; ++part) {
            const auto bodyPart = static_cast<BodyPart>(part);
            CHECK(form->parts[part] == PartName(bodyPart, row.suffix));
            CheckPart(*vfs, row, bodyPart, player);
            ++parts;
        }
    }
    CHECK(parts == 90);
}

TEST_CASE("[0006-CA-14] the body of the Skeleton in the real cache has the bones, the action and the mesh of "
          "the knowledge center, and fits player/player") {
    const Vfs* vfs = RealCacheOrSkip();
    if (vfs == nullptr) {
        return;
    }
    const CharactersData data = RepositoryData();
    const Model player = ReadPlayer(*vfs, data);
    const auto skeleton =
        std::ranges::find(data.monsters, std::uint16_t{14}, &mu::characters::Monster::number);
    REQUIRE(skeleton != data.monsters.end());
    const auto* body = std::get_if<mu::characters::MonsterBody>(&skeleton->figure);
    REQUIRE(body != nullptr);
    REQUIRE(body->parts.size() == 1);
    const std::string& name = body->parts[0];
    CHECK(name == "skill/skeleton01");

    const Model model = ReadModel(*vfs, name);
    CHECK(model.bones.size() == kSkeletonBones);
    CHECK(EmptyBonesOf(model) == kSkeletonEmptyBones);
    REQUIRE(model.clips.size() == 1);
    CHECK(model.clips[0].keyCount == 1);
    const std::vector<MeshCount> counts = CountsOf(model);
    REQUIRE(counts.size() == 1);
    CHECK(counts[0].vertices == kSkeletonMesh.vertices);
    CHECK(counts[0].triangles == kSkeletonMesh.triangles);
    CheckBonesAgainstPlayer(name, model, player);
    CHECK(LargestUsedBoneOf(model) == kSkeletonLargestBone);
}

TEST_CASE("[0006-CA-14] the 17 monster models of the data file have in the real cache the 7 actions with the "
          "keys and the lock of the knowledge center") {
    const Vfs* vfs = RealCacheOrSkip();
    if (vfs == nullptr) {
        return;
    }
    const CharactersData data = RepositoryData();
    CHECK(data.monsterModels.size() == monster_actions_table::kMonsterRows.size());
    std::array<bool, monster_actions_table::kMonsterRows.size()> used{};
    for (const auto& monsterModel : data.monsterModels) {
        const std::string& name = monsterModel.look.model;
        CAPTURE(name);
        const MonsterRow* row = RowOf(name);
        REQUIRE(row != nullptr);
        used[static_cast<std::size_t>(row - monster_actions_table::kMonsterRows.data())] = true;
        const Model model = ReadModel(*vfs, name);
        // The actions 7 to 11 are not in these models (section 8.3).
        REQUIRE(model.clips.size() == kMonsterActionCount);
        for (std::size_t action = 0; action < kMonsterActionCount; ++action) {
            CAPTURE(action);
            CHECK(model.clips[action].keyCount == row->cells[action].keys);
            CHECK(model.clips[action].lockRootXY == (action == kLockedAction));
        }
    }
    for (std::size_t row = 0; row < used.size(); ++row) {
        CAPTURE(monster_actions_table::kMonsterRows[row].model);
        CHECK(used[row]);
    }
}

TEST_CASE(
    "[0009-CA-08] on the map of Lorencia in the real cache, the walk of 39 cells has the three requests "
    "that the original client sent") {
    const Vfs* vfs = RealCacheOrSkip();
    if (vfs == nullptr) {
        return;
    }
    constexpr std::uint16_t kLorencia = 0;
    // The original asks for up to 13 steps of a path and walks one more before it looks for the next path.
    constexpr std::size_t kAskedSteps = 13;
    constexpr std::size_t kWalkedSteps = 14;
    mu::rules::WalkGround ground = ReadGround(*vfs, kLorencia);
    GridCell cell = kLorenciaWalk.front().origin;
    for (const MeasuredRequest& measured : kLorenciaWalk) {
        CAPTURE(measured.origin.y);
        CHECK(cell == measured.origin);
        const nexum::gridrpg::Path path = mu::rules::FindClickPath(ground, cell, kLorenciaTarget);
        CHECK(path.outcome == nexum::gridrpg::PathOutcome::Found);
        REQUIRE_FALSE(path.cells.empty());
        const std::size_t steps = path.cells.size() - 1;
        const std::size_t asked = std::min(steps, kAskedSteps);
        CHECK(asked == measured.steps);
        CHECK(path.cells[asked] == measured.end);
        cell = path.cells[std::min(steps, kWalkedSteps)];
    }
    CHECK(cell == kLorenciaTarget);
}
