// The puppet of the proof scene of the model viewer (ViewerCapture.hpp): a model and three textures of the
// Nexum's own, made in the code and kept in memory in the files of the cache, so the capture loads them
// through the VFS, the workers and the loader, as it loads a model of the cache. Since slice 6, the same
// puppet also comes in parts: a skeleton without meshes and three parts, each one mesh of the puppet.

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/Assets/MaterialTags.hpp"
#include "Mu/Characters/CharactersData.hpp"
#include "Mu/Viewer/ModelViewer.hpp"
#include "Mu/Viewer/ViewerCapture.hpp"
#include "Nexum/Animation/FrameAdvance.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Assets/Texture.hpp"
#include "Nexum/Core/Assert.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace mu::viewer {

namespace core = nexum::core;
using Bytes = std::vector<std::byte>;

namespace {

// The folder of the textures of the puppet, by its name, as the data of the characters take it, and by its
// path in the cache, as mu::assets::TextureFolderPathOf gives it.
constexpr std::string_view kTextureFolderName = "proof";
constexpr std::string_view kTextureFolder = "textures/proof";

// The names of the textures, as a model of the cache keeps them.
constexpr std::string_view kBodyTexture = "puppet_body.jpg";
constexpr std::string_view kArmTexture = "puppet_arm.tga";
constexpr std::string_view kGlowTexture = "puppet_glow.jpg";

// The bones, each the parent of the next one.
constexpr std::uint16_t kBodyBone = 0;
constexpr std::uint16_t kArmBone = 1;
constexpr std::uint16_t kHandBone = 2;

// The materials, in the order of the meshes.
constexpr std::uint16_t kBodyMaterial = 0;
constexpr std::uint16_t kArmMaterial = 1;
constexpr std::uint16_t kGlowMaterial = 2;

// The body stands on the ground, at the origin, its front to −Y like the front of a MU model.
constexpr core::Vec3 kBodyCenter{0.0F, 0.0F, 0.8F};
constexpr core::Vec3 kBodyHalf{0.5F, 0.3F, 0.8F};
// The shoulder, where the arm turns, in the space of the body: a little away from its side.
constexpr core::Vec3 kShoulder{0.7F, 0.0F, 1.45F};
// The arm hangs down from the shoulder, in its own space.
constexpr float kArmLength = 0.9F;
constexpr core::Vec3 kArmCenter{0.0F, 0.0F, -0.45F};
constexpr core::Vec3 kArmHalf{0.15F, 0.15F, 0.45F};
// The glow is a square at the hand, a little in front of the arm, in the space of the hand.
constexpr core::Vec3 kGlowCenter{0.0F, -0.2F, 0.0F};
constexpr core::Vec3 kGlowHalf{0.25F, 0.0F, 0.25F};

// The keys of the clip: at each one, the arm turns 30° more around Y, away from the body.
constexpr std::uint16_t kKeyCount = 4;
constexpr float kArmTurnPerKey = -0.523598776F;

// The textures are drawn texel by texel, in squares of 16 × 16 texels: one square for each face of the body
// and for the glow, and two for the arm, the second one for its back face only.
constexpr std::uint32_t kTextureSide = 16;
constexpr std::uint32_t kArmTextureWidth = 2 * kTextureSide;
constexpr std::uint32_t kArmBackColumn = kTextureSide;
// The body: a checkerboard of 4 × 4 squares, and the letter F, which reads wrongly when the image is mirrored
// or upside down.
constexpr std::uint32_t kCheckerSquare = 4;
constexpr core::Rgba8 kCheckerWarm{.r = 236, .g = 200, .b = 120, .a = 255};
constexpr core::Rgba8 kCheckerCold{.r = 120, .g = 180, .b = 236, .a = 255};
constexpr core::Rgba8 kLetter{.r = 30, .g = 24, .b = 40, .a = 255};
// The arm: half transparent in a border of 2 texels, and opaque in its middle, with four square holes. Its
// back face has a color of its own and no holes, so it shows through the holes of the front face.
constexpr core::Rgba8 kArmColor{.r = 70, .g = 190, .b = 170, .a = 255};
constexpr core::Rgba8 kArmBackColor{.r = 250, .g = 140, .b = 210, .a = 255};
constexpr core::Rgba8 kArmBorder{.r = 230, .g = 250, .b = 245, .a = 128};
constexpr core::Rgba8 kHole{.r = 0, .g = 0, .b = 0, .a = 0};
constexpr std::uint32_t kBorder = 2;
// The glow: rings around the middle, and black, which adds nothing, in the corners.
constexpr core::Rgba8 kGlowCore{.r = 255, .g = 245, .b = 190, .a = 255};
constexpr core::Rgba8 kGlowMiddle{.r = 255, .g = 160, .b = 50, .a = 255};
constexpr core::Rgba8 kGlowEdge{.r = 150, .g = 60, .b = 20, .a = 255};
constexpr core::Rgba8 kBlack{.r = 0, .g = 0, .b = 0, .a = 255};

// A face of a box, as seen from outside: its normal, and the directions of the texture to the right and up,
// with Cross(right, up) equal to the normal, so the corners go counterclockwise, the front of a triangle.
struct BoxFace {
    core::Vec3 normal;
    core::Vec3 right;
    core::Vec3 up;
};

constexpr BoxFace kBack{.normal = core::Vec3{0.0F, 1.0F, 0.0F},
                        .right = core::Vec3{-1.0F, 0.0F, 0.0F},
                        .up = core::Vec3{0.0F, 0.0F, 1.0F}};
constexpr BoxFace kLeft{.normal = core::Vec3{-1.0F, 0.0F, 0.0F},
                        .right = core::Vec3{0.0F, -1.0F, 0.0F},
                        .up = core::Vec3{0.0F, 0.0F, 1.0F}};
constexpr BoxFace kRight{.normal = core::Vec3{1.0F, 0.0F, 0.0F},
                         .right = core::Vec3{0.0F, 1.0F, 0.0F},
                         .up = core::Vec3{0.0F, 0.0F, 1.0F}};
constexpr BoxFace kBottom{.normal = core::Vec3{0.0F, 0.0F, -1.0F},
                          .right = core::Vec3{1.0F, 0.0F, 0.0F},
                          .up = core::Vec3{0.0F, -1.0F, 0.0F}};
// The top reads upright from the front: its texture goes up toward the back.
constexpr BoxFace kTop{.normal = core::Vec3{0.0F, 0.0F, 1.0F},
                       .right = core::Vec3{1.0F, 0.0F, 0.0F},
                       .up = core::Vec3{0.0F, 1.0F, 0.0F}};
constexpr BoxFace kFront{.normal = core::Vec3{0.0F, -1.0F, 0.0F},
                         .right = core::Vec3{1.0F, 0.0F, 0.0F},
                         .up = core::Vec3{0.0F, 0.0F, 1.0F}};

// The faces far from the camera of the viewer come first, the front last: a mesh that cuts and blends writes
// the depth, so the faces drawn before show through the holes and the border of those drawn after.
constexpr std::array<BoxFace, 6> kBoxFaces{kBack, kLeft, kRight, kBottom, kTop, kFront};

// How far the box goes from its center along an axis, or its opposite.
[[nodiscard]] float ExtentAlong(const core::Vec3& axis, const core::Vec3& half) noexcept {
    return (std::abs(axis.x) * half.x) + (std::abs(axis.y) * half.y) + (std::abs(axis.z) * half.z);
}

// The square of 16 × 16 texels that a face shows: in a texture `width` texels wide, from `column` on.
struct TextureSquare {
    std::uint32_t width = kTextureSide;
    std::uint32_t column = 0;
};

// Adds the face of the box around `center`, with the square of the texture on it, upright as the face says.
// The corners of the face take the middle of the texels at the corners of the square, so no pixel of the face
// samples a texel past the square, whatever the rounding of the GPU at its edges.
void AddFace(nexum::assets::ModelMesh& mesh, const BoxFace& face, const core::Vec3& center,
             const core::Vec3& half, std::uint16_t bone, TextureSquare square) {
    const core::Vec3 middle = center + (face.normal * ExtentAlong(face.normal, half));
    const core::Vec3 right = face.right * ExtentAlong(face.right, half);
    const core::Vec3 up = face.up * ExtentAlong(face.up, half);
    const auto width = static_cast<float>(square.width);
    const float left = (static_cast<float>(square.column) + 0.5F) / width;
    const float rightEdge = (static_cast<float>(square.column + kTextureSide) - 0.5F) / width;
    const float top = 0.5F / static_cast<float>(kTextureSide);
    const float bottom = 1.0F - top;
    const auto corner = [&](const core::Vec3& position, float u, float v) {
        return nexum::assets::ModelVertex{.position = position,
                                          .normal = face.normal,
                                          .uv = core::Vec2{u, v},
                                          .positionBone = bone,
                                          .normalBone = bone};
    };
    const auto first = static_cast<std::uint32_t>(mesh.vertices.size());
    // The texture starts at its top-left corner: v grows down.
    mesh.vertices.push_back(corner(middle - right - up, left, bottom));
    mesh.vertices.push_back(corner(middle + right - up, rightEdge, bottom));
    mesh.vertices.push_back(corner(middle + right + up, rightEdge, top));
    mesh.vertices.push_back(corner(middle - right + up, left, top));
    for (const std::uint32_t index : {0U, 1U, 2U, 0U, 2U, 3U}) {
        mesh.indices.push_back(first + index);
    }
}

// A box of six faces: the back one shows `back`, and the others `others`.
[[nodiscard]] nexum::assets::ModelMesh Box(std::uint16_t material, const core::Vec3& center,
                                           const core::Vec3& half, std::uint16_t bone, TextureSquare back,
                                           TextureSquare others) {
    nexum::assets::ModelMesh mesh;
    mesh.material = material;
    for (const BoxFace& face : kBoxFaces) {
        AddFace(mesh, face, center, half, bone, face.normal == kBack.normal ? back : others);
    }
    return mesh;
}

// The first `keys` keys of the clip that raises the arm: the body and the hand keep their place, and the arm
// turns at the shoulder. Its first key alone holds the arm hanging down.
[[nodiscard]] nexum::assets::ModelClip ArmClip(std::uint16_t keys) {
    nexum::assets::ModelClip clip;
    clip.keyCount = keys;
    const auto addKey = [&clip](const core::Vec3& position, const core::Vec3& euler) {
        clip.positions.push_back(position);
        clip.rotations.push_back(core::RotationFromEuler(euler));
        clip.eulerAngles.push_back(euler);
    };
    // The keys of each bone, one bone after the other (nexum::assets::ModelClip).
    for (std::uint16_t key = 0; key < keys; ++key) {
        addKey(core::Vec3{0.0F, 0.0F, 0.0F}, core::Vec3{0.0F, 0.0F, 0.0F});
    }
    for (std::uint16_t key = 0; key < keys; ++key) {
        addKey(kShoulder, core::Vec3{0.0F, kArmTurnPerKey * static_cast<float>(key), 0.0F});
    }
    for (std::uint16_t key = 0; key < keys; ++key) {
        addKey(core::Vec3{0.0F, 0.0F, -kArmLength}, core::Vec3{0.0F, 0.0F, 0.0F});
    }
    return clip;
}

// The clip of the puppet, of 4 keys, that raises the arm.
[[nodiscard]] nexum::assets::ModelClip RaiseTheArm() {
    return ArmClip(kKeyCount);
}

[[nodiscard]] core::Sha256Digest SourceOf(std::string_view name) {
    return core::Sha256Of(std::as_bytes(std::span(name)));
}

[[nodiscard]] nexum::assets::Model Puppet() {
    nexum::assets::Model model;
    model.conversionVersion = 1;
    model.source = SourceOf(kProofPuppetName);
    model.bones = {nexum::assets::ModelBone{.name = "body", .parent = -1, .empty = false},
                   nexum::assets::ModelBone{.name = "arm", .parent = kBodyBone, .empty = false},
                   nexum::assets::ModelBone{.name = "hand", .parent = kArmBone, .empty = false}};
    model.clips = {RaiseTheArm()};
    model.materials = {
        nexum::assets::ModelMaterial{.texture = std::string(kBodyTexture), .tags = 0},
        nexum::assets::ModelMaterial{.texture = std::string(kArmTexture), .tags = 0},
        nexum::assets::ModelMaterial{.texture = std::string(kGlowTexture), .tags = assets::kMaterialMayGlow}};
    nexum::assets::ModelMesh glow;
    glow.material = kGlowMaterial;
    AddFace(glow, kFront, kGlowCenter, kGlowHalf, kHandBone, TextureSquare{});
    const TextureSquare armFront{.width = kArmTextureWidth, .column = 0};
    const TextureSquare armBack{.width = kArmTextureWidth, .column = kArmBackColumn};
    model.meshes = {Box(kBodyMaterial, kBodyCenter, kBodyHalf, kBodyBone, TextureSquare{}, TextureSquare{}),
                    Box(kArmMaterial, kArmCenter, kArmHalf, kArmBone, armBack, armFront), std::move(glow)};
    return model;
}

// The skeleton of the puppet in parts: the bones and the clip of the puppet, without materials and meshes.
[[nodiscard]] nexum::assets::Model PuppetBones() {
    nexum::assets::Model model = Puppet();
    model.source = SourceOf(kProofBonesName);
    model.materials.clear();
    model.meshes.clear();
    return model;
}

// The parts of the puppet, in the order of kProofPartNames: each is one mesh of the puppet, in its order,
// with the material it uses, the bones of the puppet, and a clip of 1 key with the arm hanging down, a pose
// that no frame of the capture has, so a part drawn with its own pose would show.
[[nodiscard]] std::vector<nexum::assets::Model> PuppetParts() {
    const nexum::assets::Model whole = Puppet();
    NEXUM_ASSERT(whole.meshes.size() == kProofPartNames.size());
    std::vector<nexum::assets::Model> parts;
    parts.reserve(whole.meshes.size());
    for (std::size_t index = 0; index < whole.meshes.size(); ++index) {
        nexum::assets::Model part;
        part.conversionVersion = whole.conversionVersion;
        part.source = SourceOf(kProofPartNames[index]);
        part.bones = whole.bones;
        part.clips = {ArmClip(1)};
        nexum::assets::ModelMesh mesh = whole.meshes[index];
        part.materials = {whole.materials[mesh.material]};
        mesh.material = 0;
        part.meshes = {std::move(mesh)};
        parts.push_back(std::move(part));
    }
    return parts;
}

// Whether the texel is on the letter F, drawn from column 5 to 11 and from row 3 to 12: its stem, its top bar
// and its middle bar, shorter.
[[nodiscard]] bool OnTheLetter(std::uint32_t x, std::uint32_t y) noexcept {
    const bool stem = (x == 5 || x == 6) && y >= 3 && y <= 12;
    const bool top = (y == 3 || y == 4) && x >= 5 && x <= 11;
    const bool middle = (y == 7 || y == 8) && x >= 5 && x <= 9;
    return stem || top || middle;
}

[[nodiscard]] core::Image BodyImage() {
    core::Image image(kTextureSide, kTextureSide);
    for (std::uint32_t y = 0; y < kTextureSide; ++y) {
        for (std::uint32_t x = 0; x < kTextureSide; ++x) {
            const bool warm = ((x / kCheckerSquare) + (y / kCheckerSquare)) % 2 == 0;
            image.At(x, y) = OnTheLetter(x, y) ? kLetter : (warm ? kCheckerWarm : kCheckerCold);
        }
    }
    return image;
}

// Whether the texel is in one of the four holes: squares of 3 × 3 texels, from 4 to 6 and from 9 to 11.
[[nodiscard]] bool InAHole(std::uint32_t x, std::uint32_t y) noexcept {
    const auto inside = [](std::uint32_t at) { return (at >= 4 && at <= 6) || (at >= 9 && at <= 11); };
    return inside(x) && inside(y);
}

// The two squares of the arm, side by side: the one of the front and the sides, and the one of the back.
[[nodiscard]] core::Image ArmImage() {
    core::Image image(kArmTextureWidth, kTextureSide);
    const std::uint32_t last = kTextureSide - 1;
    for (std::uint32_t y = 0; y < kTextureSide; ++y) {
        for (std::uint32_t x = 0; x < kArmTextureWidth; ++x) {
            const std::uint32_t column = x % kTextureSide;
            const bool back = x >= kArmBackColumn;
            const bool border =
                column < kBorder || y < kBorder || column > last - kBorder || y > last - kBorder;
            const core::Rgba8 middle = back ? kArmBackColor : (InAHole(column, y) ? kHole : kArmColor);
            image.At(x, y) = border ? kArmBorder : middle;
        }
    }
    return image;
}

[[nodiscard]] core::Image GlowImage() {
    core::Image image(kTextureSide, kTextureSide);
    // The square of the distance from the middle of the texel to the middle of the image, in halves of a
    // texel, so the rings are the same on each side.
    const auto distance = [](std::uint32_t x, std::uint32_t y) {
        const int dx = (2 * static_cast<int>(x)) + 1 - static_cast<int>(kTextureSide);
        const int dy = (2 * static_cast<int>(y)) + 1 - static_cast<int>(kTextureSide);
        return (dx * dx) + (dy * dy);
    };
    for (std::uint32_t y = 0; y < kTextureSide; ++y) {
        for (std::uint32_t x = 0; x < kTextureSide; ++x) {
            const int squared = distance(x, y);
            image.At(x, y) = squared < 36    ? kGlowCore
                             : squared < 120 ? kGlowMiddle
                             : squared < 225 ? kGlowEdge
                                             : kBlack;
        }
    }
    return image;
}

[[nodiscard]] core::Result<Bytes> TextureBytes(core::Image image, std::string_view name, bool alpha) {
    const nexum::assets::TextureSize size{.width = image.Width(), .height = image.Height()};
    return nexum::assets::WriteTexture(nexum::assets::Texture{.image = std::move(image),
                                                              .original = size,
                                                              .logical = size,
                                                              .hasAlpha = alpha,
                                                              // The holes of the arm have alpha 0.
                                                              .hasHoles = alpha,
                                                              .conversionVersion = 1,
                                                              .source = SourceOf(name)});
}

// A source of the VFS with its files in memory.
class MemorySource final : public nexum::assets::VfsSource {
public:
    struct File {
        std::string name;
        Bytes bytes;
    };

    explicit MemorySource(std::vector<File> files) : m_files(std::move(files)) {
        for (const File& file : m_files) {
            m_names.push_back(file.name);
        }
    }

    [[nodiscard]] std::span<const std::string> Files() const override { return m_names; }

    [[nodiscard]] core::Result<Bytes> Read(std::size_t index, std::size_t limit) const override {
        NEXUM_ASSERT(index < m_files.size());
        const File& file = m_files[index];
        if (file.bytes.size() > limit) {
            return core::MakeError("the file " + file.name + " of the proof scene has " +
                                   std::to_string(file.bytes.size()) + " bytes, more than the limit of " +
                                   std::to_string(limit));
        }
        return file.bytes;
    }

private:
    std::vector<File> m_files;
    std::vector<std::string> m_names;
};

// Adds the file of the model `model`, named `name` as --model takes it, where the viewer looks for it, by the
// rule of the cache. `what` names the model for the reason of a refusal.
[[nodiscard]] core::Result<void> AddModelFile(std::vector<MemorySource::File>& files, std::string_view name,
                                              const nexum::assets::Model& model, std::string_view what) {
    auto bytes = nexum::assets::WriteModel(model);
    if (!bytes) {
        return core::MakeError("could not write " + std::string(what) +
                               " of the proof scene: " + bytes.error().message);
    }
    files.push_back(MemorySource::File{.name = assets::ModelCacheName(name), .bytes = std::move(*bytes)});
    return {};
}

// Adds the files of the three textures of the puppet, in its folder, where the viewer looks for them, by the
// rule of the cache.
[[nodiscard]] core::Result<void> AddTextureFiles(std::vector<MemorySource::File>& files) {
    struct TextureFile {
        std::string_view name;
        core::Image image;
        bool alpha;
    };
    std::array<TextureFile, 3> textures{
        TextureFile{.name = kBodyTexture, .image = BodyImage(), .alpha = false},
        TextureFile{.name = kArmTexture, .image = ArmImage(), .alpha = true},
        TextureFile{.name = kGlowTexture, .image = GlowImage(), .alpha = false}};
    for (TextureFile& texture : textures) {
        auto bytes = TextureBytes(std::move(texture.image), texture.name, texture.alpha);
        if (!bytes) {
            return core::MakeError("could not write the texture " + std::string(texture.name) +
                                   " of the proof scene: " + bytes.error().message);
        }
        files.push_back(MemorySource::File{.name = assets::TexturePathIn(kTextureFolder, texture.name),
                                           .bytes = std::move(*bytes)});
    }
    return {};
}

// A VFS with the files, in memory.
[[nodiscard]] core::Result<std::unique_ptr<nexum::assets::Vfs>>
MountFiles(std::vector<MemorySource::File> files) {
    auto vfs = std::make_unique<nexum::assets::Vfs>();
    if (auto mounted = vfs->Mount(std::make_unique<MemorySource>(std::move(files)), 0); !mounted) {
        return core::MakeError("could not mount the proof scene: " + mounted.error().message);
    }
    return vfs;
}

// The data of the characters that make the parts of the puppet the body of a monster over its skeleton
// (PartsSource::data). Every state of the body plays the clip of the puppet, its action 0, at the speed and
// with the end that the viewer chooses by hand when it starts (kStartSpeedSteps, and Repeat), so the puppet
// in parts moves as the whole puppet does.
[[nodiscard]] characters::CharactersData PartsData() {
    characters::CharactersData data;
    data.player = characters::ModelInFolder{.model = std::string(kProofBonesName),
                                            .textures = std::string(kTextureFolderName)};
    const characters::ActionTiming timing{.speed = static_cast<float>(kStartSpeedSteps) * kSpeedStep,
                                          .end = nexum::animation::ClipEnd::Repeat};
    const std::string source = "the proof scene of the parts, CA-07 of slice 6";
    data.playerActions.push_back(characters::PlayerAction{
        .action = 0, .timing = timing, .bonus = characters::SpeedBonus::None, .source = source});
    // The class of the body, whose speeds of the walk and of the run it takes.
    characters::CharacterClass bodyClass;
    bodyClass.id = "proof-puppet";
    bodyClass.walkSpeed = timing.speed;
    bodyClass.runSpeed = timing.speed;
    bodyClass.source = source;
    data.classes.push_back(std::move(bodyClass));
    characters::MonsterBody body;
    for (const std::string_view part : kProofPartNames) {
        body.parts.emplace_back(part);
    }
    body.textures = std::string(kTextureFolderName);
    characters::Monster monster;
    monster.number = 1;
    monster.name = std::string(kProofPartsName);
    monster.figure = std::move(body);
    // The light of a loose model: the floor of the viewer plus the light of the look level 0, and, without a
    // glow mesh, the strength of the glow 1.
    monster.lookLevel = 0;
    monster.source = source;
    data.monsters.push_back(std::move(monster));
    return data;
}

} // namespace

core::Result<CaptureSource> ProofSceneSource() {
    std::vector<MemorySource::File> files;
    if (auto added = AddModelFile(files, kProofPuppetName, Puppet(), "the puppet"); !added) {
        return tl::unexpected(added.error());
    }
    if (auto added = AddTextureFiles(files); !added) {
        return tl::unexpected(added.error());
    }
    auto vfs = MountFiles(std::move(files));
    if (!vfs) {
        return tl::unexpected(vfs.error());
    }
    return CaptureSource{.vfs = std::move(*vfs),
                         .name = std::string(kProofPuppetName),
                         .textureFolders = {std::string(kTextureFolder)}};
}

core::Result<PartsSource> ProofScenePartsSource() {
    std::vector<MemorySource::File> files;
    if (auto added = AddModelFile(files, kProofBonesName, PuppetBones(), "the skeleton of the puppet");
        !added) {
        return tl::unexpected(added.error());
    }
    const std::vector<nexum::assets::Model> parts = PuppetParts();
    for (std::size_t part = 0; part < parts.size(); ++part) {
        if (auto added = AddModelFile(files, kProofPartNames[part], parts[part],
                                      "the part " + std::string(kProofPartNames[part]));
            !added) {
            return tl::unexpected(added.error());
        }
    }
    if (auto added = AddTextureFiles(files); !added) {
        return tl::unexpected(added.error());
    }
    auto vfs = MountFiles(std::move(files));
    if (!vfs) {
        return tl::unexpected(vfs.error());
    }
    return PartsSource{.vfs = std::move(*vfs), .data = PartsData(), .monster = 0};
}

} // namespace mu::viewer
