// Writes the cache of the tests of the model viewer of MuClient (CA-15 of slice 4) into the folder given,
// whose folders models/test and textures/test exist: the model test/model and the texture of its skin. The
// model has one bone and one clip of 4 keys, and four meshes of four materials: a square with the skin, which
// the cache has; a triangle whose texture it does not have; a triangle whose texture has a name that would
// leave its folder; and a triangle with the prefix hid, which is never drawn.
//
// muonline_viewer_test_cache FOLDER

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "Mu/Assets/MaterialTags.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Assets/Texture.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Core/Sha256.hpp"
#include "Nexum/Platform/FileBytes.hpp"

namespace {

namespace assets = nexum::assets;
namespace core = nexum::core;

constexpr int kWritten = 0;
constexpr int kFailed = 1;
constexpr int kUsage = 2;

[[nodiscard]] core::Sha256Digest SourceOf(std::string_view name) {
    return core::Sha256Of(std::as_bytes(std::span(name)));
}

[[nodiscard]] assets::ModelVertex Corner(float x, float z) {
    return assets::ModelVertex{.position = core::Vec3{x, 0.0F, z},
                               .normal = core::Vec3{0.0F, -1.0F, 0.0F},
                               .uv = core::Vec2{x, z},
                               .positionBone = 0,
                               .normalBone = 0};
}

// A triangle in front of the square, a little lower than its top.
[[nodiscard]] assets::ModelMesh Triangle(std::uint16_t material, float left) {
    assets::ModelMesh mesh;
    mesh.material = material;
    mesh.vertices = {Corner(left, 0.0F), Corner(left + 0.5F, 0.0F), Corner(left, 0.5F)};
    for (assets::ModelVertex& vertex : mesh.vertices) {
        vertex.position.y = -0.01F;
    }
    mesh.indices = {0, 1, 2};
    return mesh;
}

[[nodiscard]] assets::Model TestModel() {
    assets::Model model;
    model.conversionVersion = 1;
    model.source = SourceOf("muclient viewer test model");
    model.bones = {assets::ModelBone{.name = "root", .parent = -1, .empty = false}};
    assets::ModelClip clip;
    clip.keyCount = 4;
    for (std::uint16_t key = 0; key < clip.keyCount; ++key) {
        clip.positions.push_back(core::Vec3{0.0F, 0.0F, 0.1F * static_cast<float>(key)});
        clip.rotations.push_back(core::Quat{});
        clip.eulerAngles.push_back(core::Vec3{0.0F, 0.0F, 0.0F});
    }
    model.clips = {clip};
    model.materials = {assets::ModelMaterial{.texture = "skin.jpg", .tags = 0},
                       assets::ModelMaterial{.texture = "missing.jpg", .tags = 0},
                       assets::ModelMaterial{.texture = "sub/outside.jpg", .tags = 0},
                       assets::ModelMaterial{.texture = "hidden", .tags = mu::assets::kMaterialHiddenMesh}};
    assets::ModelMesh square;
    square.material = 0;
    square.vertices = {Corner(-1.0F, 0.0F), Corner(1.0F, 0.0F), Corner(1.0F, 2.0F), Corner(-1.0F, 2.0F)};
    square.indices = {0, 1, 2, 0, 2, 3};
    model.meshes = {square, Triangle(1, -1.0F), Triangle(2, 0.0F), Triangle(3, 0.5F)};
    return model;
}

[[nodiscard]] assets::Texture SkinTexture() {
    constexpr std::uint32_t kSide = 4;
    return assets::Texture{.image =
                               core::Image(kSide, kSide, core::Rgba8{.r = 200, .g = 120, .b = 60, .a = 255}),
                           .original = assets::TextureSize{.width = kSide, .height = kSide},
                           .logical = assets::TextureSize{.width = kSide, .height = kSide},
                           .hasAlpha = false,
                           .hasHoles = false,
                           .conversionVersion = 1,
                           .source = SourceOf("muclient viewer test skin")};
}

[[nodiscard]] bool Write(const std::filesystem::path& path, std::string_view name,
                         const core::Result<std::vector<std::byte>>& bytes) {
    if (!bytes) {
        const std::string message =
            "could not make " + std::string(name) + ": " + bytes.error().message + "\n";
        std::fputs(message.c_str(), stderr);
        return false;
    }
    if (auto written = nexum::platform::WriteFileBytes(path, *bytes); !written) {
        const std::string message = written.error().message + "\n";
        std::fputs(message.c_str(), stderr);
        return false;
    }
    return true;
}

} // namespace

int main(int argc, char* argv[]) {
    const std::span<char*> arguments(argv, static_cast<std::size_t>(argc));
    if (arguments.size() != 2) {
        std::fputs("Usage: muonline_viewer_test_cache FOLDER\n", stderr);
        return kUsage;
    }
    const std::filesystem::path folder(arguments[1]);
    const bool model =
        Write(folder / "models" / "test" / "model.nxmodel", "the model", assets::WriteModel(TestModel()));
    const bool skin = Write(folder / "textures" / "test" / "skin.jpg.ktx2", "the texture",
                            assets::WriteTexture(SkinTexture()));
    return model && skin ? kWritten : kFailed;
}
