// The command export (CA-13 of slice 3), in caches of the tests written in the build folder, with models and
// textures of content of the Nexum's own: the textures are looked for by name only in the folders given with
// --textures, in their order; without a folder, or without finding the texture, the material goes without an
// image and the output warns; the meshes with the prefix hid stay out, and the output says how many; the
// warnings about the normals and about the speed of the animations; the exit codes; and nothing in the cache
// changes.
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <cgltf.h>
#include <doctest/doctest.h>

#include "EngineModels.hpp"
#include "GltfFile.hpp"
#include "InstallationFolder.hpp"
#include "Mu/Assets/MaterialTags.hpp"
#include "MuImport/App/Commands.hpp"
#include "MuImport/App/ModelExport.hpp"
#include "MuImport/Output/ApproximateNormals.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Assets/Texture.hpp"
#include "Nexum/Platform/Png.hpp"

namespace {

namespace fs = std::filesystem;

using muimport::app::kExitFailed;
using muimport::app::kExitFinished;
using muimport::app::kExitUsageError;
using muimport::tests::Bone;
using muimport::tests::Checked;
using muimport::tests::Clip;
using muimport::tests::Decoded;
using muimport::tests::FileContent;
using muimport::tests::FolderSnapshot;
using muimport::tests::FreshFolder;
using muimport::tests::Key;
using muimport::tests::Radians;
using muimport::tests::ReadGltf;
using muimport::tests::TestTexture;
using muimport::tests::Vertex;
using muimport::tests::WriteInstallationFile;
using nexum::assets::Model;
using nexum::assets::ModelMaterial;
using nexum::assets::ModelMesh;
using nexum::assets::Texture;
using nexum::core::Vec3;

constexpr std::string_view kSpeedLine =
    "Warning: the animations play at 10 keys per second, only to check the model: this is not the speed of "
    "the game.\n";

class KeptOutput final : public muimport::app::CommandOutput {
public:
    std::string output;
    std::string errors;

    void WriteOutput(std::string_view text) override { output += text; }
    void WriteError(std::string_view text) override { errors += text; }
};

struct Ran {
    int exitCode = -1;
    std::string output;
    std::string errors;
};

[[nodiscard]] Ran Run(const std::vector<std::string>& arguments) {
    std::vector<std::string_view> views{"muimport", "export"};
    views.insert(views.end(), arguments.begin(), arguments.end());
    KeptOutput output;
    const int exitCode = muimport::app::RunCommand(views, output);
    return Ran{.exitCode = exitCode, .output = std::move(output.output), .errors = std::move(output.errors)};
}

[[nodiscard]] ModelMaterial Material(std::string texture, std::uint32_t tags) {
    ModelMaterial material;
    material.texture = std::move(texture);
    material.tags = tags;
    return material;
}

// A triangle of the material, with the vertices in the child (bone 1) and the normals in the root (bone 0):
// the turn of the child makes its three corners approximate.
[[nodiscard]] ModelMesh Triangle(std::uint16_t material) {
    const Vec3 up{0.0F, 0.0F, 1.0F};
    ModelMesh mesh;
    mesh.material = material;
    mesh.vertices = {Vertex(Vec3{0.0F, 0.0F, 0.0F}, 1, up, 0), Vertex(Vec3{1.0F, 0.0F, 0.0F}, 1, up, 0),
                     Vertex(Vec3{0.0F, 1.0F, 0.0F}, 1, up, 0)};
    mesh.indices = {0, 1, 2};
    return mesh;
}

// The model of the tests: a root and a child that turns 1 degree at the second key of its clip, and five
// meshes, one for each material: a texture with capitals, a texture with alpha, one with the prefix hid, one
// that no folder has, and one whose name has a "/". The second mesh has a normal of length 0.
[[nodiscard]] Model ExportedModel() {
    Model model;
    model.bones = {Bone(-1, false), Bone(0, false)};
    model.bones[0].name = "raiz";
    model.bones[1].name = "filho";
    const Key still{Vec3{0.0F, 0.0F, 0.0F}, Vec3{0.0F, 0.0F, 0.0F}};
    const Key turned{Vec3{0.0F, 0.0F, 0.0F}, Vec3{Radians(1.0), 0.0F, 0.0F}};
    model.clips = {Clip({{still, still}, {still, turned}})};
    model.materials = {Material("Pele.JPG", 0), Material("asa.tga", 0),
                       Material("hid_sombra.jpg", mu::assets::kMaterialHiddenMesh), Material("falta.jpg", 0),
                       Material("sub/x.jpg", 0)};
    for (std::uint16_t material = 0; material < 5; ++material) {
        model.meshes.push_back(Triangle(material));
    }
    model.meshes[1].vertices[2].normal = Vec3{0.0F, 0.0F, 0.0F};
    return Checked(std::move(model));
}

void WriteCacheModel(const fs::path& cache, std::string_view path, const Model& model) {
    const auto bytes = nexum::assets::WriteModel(model);
    REQUIRE(bytes.has_value());
    WriteInstallationFile(cache, path, *bytes);
}

void WriteCacheTexture(const fs::path& cache, std::string_view path, const Texture& texture) {
    const auto bytes = nexum::assets::WriteTexture(texture);
    REQUIRE(bytes.has_value());
    WriteInstallationFile(cache, path, *bytes);
}

// The textures of the cache of the tests: the skin in the folders one and two, with different pixels, and the
// wing, with alpha and the cutout, only in the folder two.
[[nodiscard]] Texture SkinOfOne() {
    return TestTexture(2, 2, 10, false, false);
}

[[nodiscard]] Texture SkinOfTwo() {
    return TestTexture(2, 2, 70, false, false);
}

[[nodiscard]] Texture Wing() {
    return TestTexture(4, 2, 130, true, true);
}

// A cache with the model at models/monster/m.nxmodel and the textures.
[[nodiscard]] fs::path WrittenCache(std::string_view name) {
    const fs::path root = FreshFolder(name);
    const fs::path cache = root / "Cache";
    WriteCacheModel(cache, "models/monster/m.nxmodel", ExportedModel());
    WriteCacheTexture(cache, "textures/one/pele.jpg.ktx2", SkinOfOne());
    WriteCacheTexture(cache, "textures/two/pele.jpg.ktx2", SkinOfTwo());
    WriteCacheTexture(cache, "textures/two/asa.tga.ktx2", Wing());
    return root;
}

// The image of the material of the glTF, decoded.
[[nodiscard]] nexum::core::Image ImageOf(const ReadGltf& gltf, std::size_t material) {
    const cgltf_texture* texture =
        gltf->materials[material].pbr_metallic_roughness.base_color_texture.texture;
    REQUIRE(texture != nullptr);
    const cgltf_buffer_view* view = texture->image->buffer_view;
    const auto png =
        nexum::platform::DecodePng(std::as_bytes(std::span(cgltf_buffer_view_data(view), view->size)));
    REQUIRE(png.has_value());
    return *png;
}

[[nodiscard]] bool HasImage(const ReadGltf& gltf, std::size_t material) {
    return gltf->materials[material].pbr_metallic_roughness.base_color_texture.texture != nullptr;
}

[[nodiscard]] std::string ApproximateLine(std::size_t corners) {
    return "Warning: " + muimport::output::ApproximateNormalWarning(corners).value() + ".\n";
}

} // namespace

TEST_CASE(
    "[0003-CA-13] the export looks for each texture in the folders given, in their order, and says what "
    "it did not find") {
    const fs::path root = WrittenCache("export_textures");
    const fs::path cache = root / "Cache";
    const auto before = FolderSnapshot(cache);

    const Ran ran = Run({"--cache", cache.string(), "--model", "Monster/M", "--textures", "One", "--textures",
                         "two", "--out", (root / "m.glb").string()});
    CHECK(ran.exitCode == kExitFinished);
    CHECK(ran.errors.empty());
    CHECK(ran.output ==
          "1 mesh with the prefix hid stays out of the glTF.\n"
          "Warning: the texture falta.jpg of the material 3 is not in textures/one/falta.jpg.ktx2 or "
          "textures/two/falta.jpg.ktx2: the material goes without an image.\n"
          "Warning: the texture sub/x.jpg of the material 4 is not looked for, because its name has \"/\", "
          "\"\\\" or \":\", or is \".\" or \"..\": the material goes without an image.\n"
          "Warning: 1 normal of length 0 points up, (0, 1, 0), in the glTF.\n" +
              ApproximateLine(12) + std::string(kSpeedLine) +
              "The glTF was written, with 2 bones, 4 meshes, 1 animation and 2 images.\n");

    const ReadGltf gltf(FileContent(root / "m.glb"));
    REQUIRE(gltf->materials_count == 4);
    CHECK(Decoded(gltf->materials[0].name) == "Pele.JPG");
    CHECK(Decoded(gltf->scene->name) == "monster/m");
    // The skin of the first folder, though the second also has one.
    CHECK(ImageOf(gltf, 0) == SkinOfOne().image);
    CHECK(ImageOf(gltf, 1) == Wing().image);
    CHECK(gltf->materials[1].alpha_mode == cgltf_alpha_mode_mask);
    CHECK_FALSE(HasImage(gltf, 2));
    CHECK_FALSE(HasImage(gltf, 3));
    // The export only reads the cache.
    CHECK(FolderSnapshot(cache) == before);

    // In the other order, the skin of the second folder.
    const Ran reversed = Run({"--cache", cache.string(), "--model", "monster/m", "--textures", "two",
                              "--textures", "one", "--out", (root / "r.glb").string()});
    CHECK(reversed.exitCode == kExitFinished);
    const ReadGltf other(FileContent(root / "r.glb"));
    CHECK(ImageOf(other, 0) == SkinOfTwo().image);
    CHECK(ImageOf(other, 1) == Wing().image);
}

TEST_CASE("[0003-CA-13] without --textures, every material goes without an image, and the output says so") {
    const fs::path root = WrittenCache("export_no_textures");
    const Ran ran = Run(
        {"--cache", (root / "Cache").string(), "--model", "monster/m", "--out", (root / "m.glb").string()});
    CHECK(ran.exitCode == kExitFinished);
    CHECK(
        ran.output ==
        "1 mesh with the prefix hid stays out of the glTF.\n"
        "Warning: the texture Pele.JPG of the material 0 is not looked for, because no folder was given with "
        "--textures: the material goes without an image.\n"
        "Warning: the texture asa.tga of the material 1 is not looked for, because no folder was given with "
        "--textures: the material goes without an image.\n"
        "Warning: the texture falta.jpg of the material 3 is not looked for, because no folder was given "
        "with "
        "--textures: the material goes without an image.\n"
        "Warning: the texture sub/x.jpg of the material 4 is not looked for, because its name has \"/\", "
        "\"\\\" or \":\", or is \".\" or \"..\": the material goes without an image.\n"
        "Warning: 1 normal of length 0 points up, (0, 1, 0), in the glTF.\n" +
            ApproximateLine(12) + std::string(kSpeedLine) +
            "The glTF was written, with 2 bones, 4 meshes, 1 animation and 0 images.\n");
    const ReadGltf gltf(FileContent(root / "m.glb"));
    CHECK(gltf->images_count == 0);
}

TEST_CASE(
    "[0003-CA-13] a texture of the cache that is not valid ends the search with an error and the code 1") {
    const fs::path root = WrittenCache("export_bad_texture");
    const fs::path cache = root / "Cache";
    const std::vector<std::byte> garbage(8, std::byte{'X'});
    WriteInstallationFile(cache, "textures/one/asa.tga.ktx2", garbage);

    const Ran ran = Run({"--cache", cache.string(), "--model", "monster/m", "--textures", "one", "--textures",
                         "two", "--out", (root / "m.glb").string()});
    CHECK(ran.exitCode == kExitFailed);
    CHECK(ran.errors == "muimport: the texture asa.tga of the material 1, textures/one/asa.tga.ktx2, is not "
                        "valid: " +
                            nexum::assets::ParseTexture(garbage).error().message +
                            "; the material goes without an image\n");
    // The glTF is written anyway, and the wing of the folder two is not taken in its place.
    const ReadGltf gltf(FileContent(root / "m.glb"));
    CHECK(ImageOf(gltf, 0) == SkinOfOne().image);
    CHECK_FALSE(HasImage(gltf, 1));
}

TEST_CASE("[0003-CA-13] a model that the cache does not have, or that is not valid, ends with the code 1") {
    const fs::path root = WrittenCache("export_bad_model");
    const fs::path cache = root / "Cache";
    const std::vector<std::byte> garbage(8, std::byte{'X'});
    WriteInstallationFile(cache, "models/monster/bad.nxmodel", garbage);

    const Ran missing =
        Run({"--cache", cache.string(), "--model", "monster/none", "--out", (root / "m.glb").string()});
    CHECK(missing.exitCode == kExitFailed);
    CHECK(missing.errors == "muimport: the cache has no model models/monster/none.nxmodel: import the "
                            "installation first, or check the name of the model\n");
    CHECK(missing.output.empty());

    const Ran bad =
        Run({"--cache", cache.string(), "--model", "monster/bad", "--out", (root / "m.glb").string()});
    CHECK(bad.exitCode == kExitFailed);
    CHECK(bad.errors == "muimport: the model models/monster/bad.nxmodel of the cache is not valid: " +
                            nexum::assets::ParseModel(garbage).error().message + "\n");
    CHECK_FALSE(fs::exists(root / "m.glb"));
}

TEST_CASE(
    "[0003-CA-13] a cache that does not exist, a name that leaves the cache and a glTF inside the cache "
    "end with the code 2") {
    const fs::path root = WrittenCache("export_usage");
    const fs::path cache = root / "Cache";
    const std::string out = (root / "m.glb").string();
    const auto before = FolderSnapshot(cache);

    struct Case {
        std::vector<std::string> arguments;
        std::string error;
    };
    for (const Case& refused : std::vector<Case>{
             {{"--cache", (root / "None").string(), "--model", "monster/m", "--out", out},
              "muimport: the folder of the cache does not exist\n"},
             {{"--cache", cache.string(), "--model", "../m", "--out", out},
              "muimport: the model models/../m.nxmodel has the part .. at its byte 7\n"},
             {{"--cache", cache.string(), "--model", "monster\\m", "--out", out},
              "muimport: the model models/monster\\m.nxmodel has the character \\ at its byte 14\n"},
             {{"--cache", cache.string(), "--model", "monster/m", "--textures", "..", "--out", out},
              "muimport: the folder of textures textures/.. has the part .. at its byte 9\n"},
             {{"--cache", cache.string(), "--model", "monster/m", "--textures", "one/", "--out", out},
              "muimport: the folder of textures textures/one/ has an empty part at its byte 13\n"},
             {{"--cache", cache.string(), "--model", "monster/m", "--out", (cache / "m.glb").string()},
              "muimport: the file of the glTF would be inside the cache, which only the import writes\n"},
             {{"--cache", cache.string(), "--model", "monster/m", "--out",
               (cache / "models" / "monster" / "m.nxmodel").string()},
              "muimport: the file of the glTF would be inside the cache, which only the import writes\n"},
         }) {
        CAPTURE(refused.error);
        const Ran ran = Run(refused.arguments);
        CHECK(ran.exitCode == kExitUsageError);
        CHECK(ran.errors == refused.error);
        CHECK(ran.output.empty());
    }
    CHECK_FALSE(fs::exists(root / "m.glb"));
    CHECK(FolderSnapshot(cache) == before);
}

TEST_CASE("[0003-CA-13] the names of the cache come from the names given, with the ASCII letters in small "
          "letters") {
    CHECK(muimport::app::ModelPathOf("Monster/Monster97").value() == "models/monster/monster97.nxmodel");
    CHECK(muimport::app::TextureFolderPathOf("Object1/Sub").value() == "textures/object1/sub");
    CHECK(muimport::app::ModelPathOf("Monster/M\xC3\x89").value() == "models/monster/m\xC3\x89.nxmodel");
}
