// The inspectors of the model and of the animation of slice 5 (CA-12), in a shell with the kinds of a model
// and of a clip, each with its inspector, beside the viewer of the tests: the bones of the model, with the
// names as the cache keeps them (%XX, decision 6 of the spec); its meshes, with the state, the texture and
// the triangles; its textures, with the size and the small image under the pointer; the model that loads and
// the one that could not be opened; only the lines in sight of a long list; and the keys, the end and the
// lock of the root of the clip chosen, also when the model shown no longer has it. The viewer, its list and
// the shell are those of ViewerShell.hpp, which reads what the Inspector shows.
#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Mu/Assets/MaterialTags.hpp"
#include "Mu/Assets/MeshDrawing.hpp"
#include "Mu/Viewer/AnimationInspector.hpp"
#include "Mu/Viewer/AnimationsPanel.hpp"
#include "Mu/Viewer/ModelInspector.hpp"
#include "Mu/Viewer/ModelViewer.hpp"
#include "Mu/Viewer/ModelsPanel.hpp"
#include "Nexum/Animation/FrameAdvance.hpp"
#include "Nexum/AssetLoading/ModelLoader.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Assets/Texture.hpp"
#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Authoring/GuiTexture.hpp"
#include "Nexum/Authoring/Inspector.hpp"
#include "Nexum/Authoring/Selection.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Core/Sha256.hpp"
#include "Nexum/Platform/Window.hpp"
#include "Nexum/Render/TextureStore.hpp"
#include "ViewerSetup.hpp"
#include "ViewerShell.hpp"
#include "ViewerTestCache.hpp"

namespace {

namespace asset_loading = nexum::asset_loading;
namespace assets = nexum::assets;
namespace authoring = nexum::authoring;
namespace core = nexum::core;
using mu::viewer::AnimationInspector;
using mu::viewer::ModelInspector;
using nexum::animation::ClipEnd;
using viewer_shell::Shows;
using viewer_test_cache::CacheFile;

// The size of the scene of proof of the slice.
constexpr nexum::platform::PixelSize kShellTarget{.width = 1024, .height = 768};
constexpr std::string_view kOtherName = "test/other";
constexpr std::string_view kBrokenName = "test/broken";
constexpr std::string_view kBonesName = "test/bones";
constexpr std::string_view kGlassPath = "textures/test/glass.tga.ktx2";
// The bones of the model with the long list: the most a model has.
constexpr std::size_t kManyBones = assets::kMostModelBones;

// The keys of a bone that is not empty, after those of the bones before it: the identity, a little above its
// parent.
void AddBoneKeys(assets::ModelClip& clip) {
    for (std::uint16_t key = 0; key < clip.keyCount; ++key) {
        clip.positions.push_back(core::Vec3{0.0F, 0.0F, 0.5F});
        clip.rotations.push_back(core::Quat{});
        clip.eulerAngles.push_back(core::Vec3{0.0F, 0.0F, 0.0F});
    }
}

[[nodiscard]] assets::ModelMesh TriangleOf(std::uint16_t material, float left) {
    assets::ModelMesh mesh;
    mesh.material = material;
    mesh.vertices = {viewer_setup::Corner(left, -0.02F, 0.0F),
                     viewer_setup::Corner(left + 0.5F, -0.02F, 0.0F),
                     viewer_setup::Corner(left, -0.02F, 0.5F)};
    mesh.indices = {0, 1, 2};
    return mesh;
}

// The model of the tests of the screen of the viewer (ViewerSetup.hpp: the clips of 4 keys, none and 1; the
// square with the skin, the triangle hidden by the prefix hid, the triangle whose texture is not in the cache
// and the mesh with nothing to draw), with more: a child of the root and an empty bone, whose names have the
// %XX that the importer writes for the bytes outside ASCII; the lock of the root in the third clip; and a
// triangle that glows (the letter R) and one with the glass, whose alpha channel cuts and blends.
[[nodiscard]] assets::Model InspectedModel() {
    assets::Model model = viewer_setup::TestModel();
    model.bones.push_back(assets::ModelBone{.name = "Bip01 %B0%A1", .parent = 0, .empty = false});
    model.bones.push_back(assets::ModelBone{.name = "%C7%D1", .parent = -1, .empty = true});
    for (assets::ModelClip& clip : model.clips) {
        AddBoneKeys(clip);
    }
    model.clips[2].lockRootXY = true;
    model.materials.push_back(
        assets::ModelMaterial{.texture = "skin.jpg", .tags = mu::assets::kMaterialMayGlow});
    model.materials.push_back(assets::ModelMaterial{.texture = "glass.tga", .tags = 0});
    model.meshes.push_back(TriangleOf(3, 0.0F));
    model.meshes.push_back(TriangleOf(4, 0.5F));
    return model;
}

// The model of the tests with one clip of 2 keys.
[[nodiscard]] assets::Model OtherModel() {
    assets::Model model = viewer_setup::TestModel();
    model.clips = {viewer_setup::RootClip(2, core::Vec3{})};
    return model;
}

// The model of the tests with the most bones a model has: the root, and the others empty.
[[nodiscard]] assets::Model ManyBonesModel() {
    assets::Model model = viewer_setup::TestModel();
    for (std::size_t bone = 1; bone < kManyBones; ++bone) {
        model.bones.push_back(
            assets::ModelBone{.name = "empty" + std::to_string(bone), .parent = -1, .empty = true});
    }
    return model;
}

// The glass: 8 × 2 pixels with an alpha channel, half transparent.
[[nodiscard]] std::vector<std::byte> GlassBytes() {
    const assets::Texture texture{
        .image = core::Image(8, 2, core::Rgba8{.r = 90, .g = 160, .b = 220, .a = 128}),
        .original = assets::TextureSize{.width = 8, .height = 2},
        .logical = assets::TextureSize{.width = 8, .height = 2},
        .hasAlpha = true,
        .hasHoles = false,
        .conversionVersion = 1,
        .source = core::Sha256Of(std::as_bytes(std::span(std::string_view("glass"))))};
    auto bytes = assets::WriteTexture(texture);
    REQUIRE_MESSAGE(bytes.has_value(), (bytes ? "" : bytes.error().message));
    return std::move(*bytes);
}

// test/model, its skin and its glass, test/other, test/broken (the first half of the bytes of test/model) and
// test/bones. The cache has no index, so the list of models is refused, which the inspectors do not read.
[[nodiscard]] std::vector<CacheFile> InspectorCacheFiles() {
    std::vector<std::byte> model = viewer_setup::BytesOf(InspectedModel());
    std::vector<std::byte> broken(model.begin(),
                                  model.begin() + static_cast<std::ptrdiff_t>(model.size() / 2));
    std::vector<CacheFile> files;
    files.push_back(CacheFile{.name = std::string(viewer_setup::kModelPath), .bytes = std::move(model)});
    files.push_back(
        CacheFile{.name = std::string(viewer_setup::kSkinPath), .bytes = viewer_setup::SkinBytes()});
    files.push_back(CacheFile{.name = std::string(kGlassPath), .bytes = GlassBytes()});
    files.push_back(
        CacheFile{.name = "models/test/other.nxmodel", .bytes = viewer_setup::BytesOf(OtherModel())});
    files.push_back(CacheFile{.name = "models/test/broken.nxmodel", .bytes = std::move(broken)});
    files.push_back(
        CacheFile{.name = "models/test/bones.nxmodel", .bytes = viewer_setup::BytesOf(ManyBonesModel())});
    return files;
}

// A viewer of the tests, and a shell with the kinds of a model and of a clip, each with its inspector, and so
// the Inspector, the one panel of the shell.
struct InspectorsFixture : viewer_shell::ViewerShell {
    std::optional<authoring::SelectionKind> modelKind;
    std::optional<authoring::SelectionKind> animationKind;
    ModelInspector* modelInspector = nullptr;

    InspectorsFixture() : ViewerShell(InspectorCacheFiles(), kShellTarget) {
        auto madeModel = std::make_unique<ModelInspector>(*setup->viewer, setup->textures);
        modelInspector = madeModel.get();
        modelKind = AddKind(mu::viewer::kModelKindTitle, std::move(madeModel));
        animationKind =
            AddKind(mu::viewer::kAnimationKindTitle, std::make_unique<AnimationInspector>(*setup->viewer));
        Frames(viewer_shell::kSettledFrames);
    }

    [[nodiscard]] mu::viewer::ModelViewer& Viewer() const { return *setup->viewer; }

    // Opens the model `name` in the viewer, and frames until no model loads.
    void OpenAndWait(std::string_view name) {
        const core::Result<void> opened = Viewer().Open(name);
        REQUIRE_MESSAGE(opened.has_value(), (opened ? "" : opened.error().message));
        WaitForTheLoading();
    }

    // Opens the model `name` in the viewer, and frames until it is shown.
    void Show(std::string_view name) {
        OpenAndWait(name);
        REQUIRE(Viewer().ModelShown());
    }

    // The texture of the model shown whose name in the cache is `found`.
    [[nodiscard]] nexum::render::TextureHandle TextureNamed(std::string_view found) const {
        const asset_loading::LoadedModel* const shown = Viewer().Shown();
        REQUIRE(shown != nullptr);
        for (const asset_loading::MaterialTexture& material : shown->materials) {
            if (material.found == found) {
                return material.texture;
            }
        }
        FAIL("the model shown has no texture ", found);
        return {};
    }

    // A frame whose drawing is made, without sending it to a target, and the size of the image of `texture`
    // that it draws, in pixels of the target; nothing when it draws none.
    [[nodiscard]] std::optional<core::Vec2> ImageDrawn(nexum::render::TextureHandle texture) {
        viewer_setup::RunFrame(*setup, viewer_setup::kNoTime);
        shell.BeginFrame(target, viewer_shell::kShellFrame);
        shell.DrawTools();
        // In place of the shell's EndFrame, which ends the frame without making its drawing.
        ImGui::Render();
        const ImDrawData* const drawData = ImGui::GetDrawData();
        REQUIRE(drawData != nullptr);
        const auto id = static_cast<ImTextureID>(authoring::GuiTexture(texture));
        for (const ImDrawList* drawList : drawData->CmdLists) {
            for (const ImDrawCmd& command : drawList->CmdBuffer) {
                if (command.TexRef._TexData != nullptr || command.TexRef._TexID != id) {
                    continue;
                }
                core::Vec2 least{std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
                core::Vec2 most{std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest()};
                for (unsigned int element = 0; element < command.ElemCount; ++element) {
                    const ImDrawIdx index =
                        drawList->IdxBuffer[static_cast<int>(command.IdxOffset + element)];
                    const ImVec2 corner =
                        drawList->VtxBuffer[static_cast<int>(command.VtxOffset + index)].pos;
                    least = core::Vec2{std::min(least.x, corner.x), std::min(least.y, corner.y)};
                    most = core::Vec2{std::max(most.x, corner.x), std::max(most.y, corner.y)};
                }
                return core::Vec2{most.x - least.x, most.y - least.y};
            }
        }
        return std::nullopt;
    }

private:
    [[nodiscard]] authoring::SelectionKind AddKind(std::string_view title,
                                                   std::unique_ptr<authoring::Inspector> inspector) {
        auto kind = shell.AddSelectionKind(title, std::move(inspector));
        REQUIRE_MESSAGE(kind.has_value(), (kind ? "" : kind.error().message));
        return *kind;
    }
};

} // namespace

TEST_CASE("[0005-CA-12] the inspector of the model shows its bones with the names of the cache, its meshes "
          "with the state, the texture and the triangles, and its textures with the size") {
    InspectorsFixture fixture;
    fixture.Show(viewer_setup::kModelName);
    // The value of a model is its place in the list of models, which the inspector does not need: the viewer
    // shows one model, the one it opened last.
    fixture.shell.Choice().Choose(*fixture.modelKind, 0);
    const std::string shown = fixture.ShownText();
    INFO("what ImGui shows:\n", shown);
    CHECK(Shows(shown, "Modelo test/model"));

    // The bones, counted from 1, with the names as the cache keeps them.
    CHECK(Shows(shown, "Ossos (3)"));
    CHECK(Shows(shown, "1. root (raiz)"));
    CHECK(Shows(shown, "2. Bip01 %B0%A1 (pai 1)"));
    CHECK(Shows(shown, "3. %C7%D1 (vazio)"));

    // The meshes, each with the texture its material names, the state it is drawn in and its triangles.
    CHECK(Shows(shown, "Malhas (6)"));
    CHECK(Shows(shown, "1. skin.jpg: opaco, 2 triângulos"));
    CHECK(Shows(shown, "2. hidden (não está no cache): fora do desenho, 1 triângulo"));
    CHECK(Shows(shown, "3. missing.jpg (não está no cache): opaco, 1 triângulo"));
    CHECK(Shows(shown, "4. skin.jpg: nada a desenhar"));
    CHECK(Shows(shown, "5. skin.jpg: brilho, 1 triângulo"));
    CHECK(Shows(shown, "6. glass.tga: recortado e misturado, 1 triângulo"));

    // The textures sent for the model, once each, by their names in the cache, with their sizes.
    CHECK(Shows(shown, "Texturas (2)"));
    CHECK(Shows(shown, "1. textures/test/skin.jpg.ktx2: 4 × 4"));
    CHECK(Shows(shown, "2. textures/test/glass.tga.ktx2: 8 × 2"));

    // The states are those the viewer draws the meshes in.
    const std::span<const mu::assets::MeshState> states = fixture.Viewer().MeshStates();
    REQUIRE(states.size() == 6);
    CHECK(states[1] == mu::assets::MeshState::LeftOut);
    CHECK(states[4] == mu::assets::MeshState::Glow);
    CHECK(states[5] == mu::assets::MeshState::CutAndBlend);
}

TEST_CASE("[0005-CA-12] the line of a texture in the inspector of the model shows its small image under the "
          "pointer") {
    InspectorsFixture fixture;
    fixture.Show(viewer_setup::kModelName);
    fixture.shell.Choice().Choose(*fixture.modelKind, 0);
    const nexum::render::TextureHandle glass = fixture.TextureNamed(kGlassPath);
    const nexum::render::TextureHandle skin = fixture.TextureNamed(viewer_setup::kSkinPath);
    // Without the pointer on a line, no image.
    fixture.Frame();
    CHECK_FALSE(fixture.ImageDrawn(glass).has_value());
    CHECK_FALSE(fixture.ImageDrawn(skin).has_value());

    // The pointer on the line of the glass: its image, with its larger side ModelInspector::kImageSide pixels
    // and the proportion of the texture, and only its.
    const std::optional<core::Vec2> line = fixture.modelInspector->TextureMiddle(1);
    REQUIRE(line.has_value());
    static_cast<void>(fixture.shell.OnEvent(viewer_shell::PointerAt(*line)));
    fixture.Frame();
    const std::optional<core::Vec2> image = fixture.ImageDrawn(glass);
    REQUIRE(image.has_value());
    CHECK(image->x == doctest::Approx(ModelInspector::kImageSide));
    CHECK(image->y == doctest::Approx(ModelInspector::kImageSide / 4.0F));
    CHECK_FALSE(fixture.ImageDrawn(skin).has_value());

    // The pointer away from the lines: no image again.
    static_cast<void>(fixture.shell.OnEvent(viewer_shell::PointerAt(core::Vec2{1.0F, 760.0F})));
    fixture.Frame();
    CHECK_FALSE(fixture.ImageDrawn(glass).has_value());
}

TEST_CASE("[0005-CA-12] the inspector of the model says when no model is shown, while the model loads, and "
          "when it could not be opened") {
    InspectorsFixture fixture;
    fixture.shell.Choice().Choose(*fixture.modelKind, 0);
    std::string shown = fixture.ShownText();
    INFO("what ImGui shows without a model:\n", shown);
    CHECK(Shows(shown, "Nenhum modelo na tela."));
    CHECK_FALSE(Shows(shown, "Ossos"));

    // A model asked while another loads waits for it: both frames show that it loads.
    REQUIRE(fixture.Viewer().Open(viewer_setup::kModelName).has_value());
    REQUIRE(fixture.Viewer().Open(kOtherName).has_value());
    shown = fixture.ShownText();
    INFO("what ImGui shows while test/other waits:\n", shown);
    CHECK(Shows(shown, "Carregando o modelo test/other..."));
    CHECK_FALSE(Shows(shown, "Ossos"));
    fixture.WaitForTheLoading();
    shown = fixture.ShownText();
    INFO("what ImGui shows with test/other:\n", shown);
    CHECK(Shows(shown, "Modelo test/other"));

    // A model that could not be opened, and why, as the panel Models says it.
    fixture.OpenAndWait(kBrokenName);
    REQUIRE(fixture.Viewer().Failure().has_value());
    shown = fixture.ShownText();
    INFO("what ImGui shows with test/broken:\n", shown);
    CHECK(Shows(shown, "O modelo test/broken não abriu: " + fixture.Viewer().Failure()->reason));
    CHECK_FALSE(Shows(shown, "Ossos"));
}

TEST_CASE("[0005-CA-12] the inspector of the model draws only the lines in sight of a long list of bones") {
    InspectorsFixture fixture;
    fixture.Show(kBonesName);
    fixture.shell.Choice().Choose(*fixture.modelKind, 0);
    // With the log of ImGui, every line is drawn (ViewerShell::ShownText).
    {
        const std::string shown = fixture.ShownText();
        INFO("what ImGui shows:\n", shown);
        CHECK(Shows(shown, "Ossos (1024)"));
        CHECK(Shows(shown, "1024. empty1023 (vazio)"));
        CHECK(Shows(shown, "Malhas (4)"));
        CHECK(fixture.modelInspector->LinesDrawn() == kManyBones + 4 + 1);
    }

    // Without it, only those in sight, and a line of each list out of sight, which measures the lines.
    fixture.Frame();
    MESSAGE("lines drawn: ", fixture.modelInspector->LinesDrawn());
    CHECK(fixture.modelInspector->LinesDrawn() > 2);
    CHECK(fixture.modelInspector->LinesDrawn() < 100);
}

TEST_CASE("[0005-CA-12] the inspector of the animation shows the keys, the end and the lock of the root of "
          "the clip chosen") {
    InspectorsFixture fixture;
    mu::viewer::ModelViewer& viewer = fixture.Viewer();
    fixture.Show(viewer_setup::kModelName);
    authoring::Selection& choice = fixture.shell.Choice();

    choice.Choose(*fixture.animationKind, 0);
    std::string shown = fixture.ShownText();
    INFO("what ImGui shows with the first clip:\n", shown);
    CHECK(Shows(shown, "Animação 1 de 3 do modelo test/model"));
    CHECK(Shows(shown, "4 chaves"));
    CHECK(Shows(shown, "Fim da animação: Repetir"));
    CHECK(Shows(shown, "Trava da raiz (X e Y): não"));

    choice.Choose(*fixture.animationKind, 2);
    viewer.SetEnd(ClipEnd::StopAtEnd);
    shown = fixture.ShownText();
    INFO("what ImGui shows with the third clip:\n", shown);
    CHECK(Shows(shown, "Animação 3 de 3 do modelo test/model"));
    CHECK(Shows(shown, "1 chave"));
    CHECK(Shows(shown, "Fim da animação: Parar no fim"));
    CHECK(Shows(shown, "Trava da raiz (X e Y): sim"));

    choice.Choose(*fixture.animationKind, 1);
    shown = fixture.ShownText();
    INFO("what ImGui shows with the clip without keys:\n", shown);
    CHECK(Shows(shown, "Animação 2 de 3 do modelo test/model"));
    CHECK(Shows(shown, "Sem chaves: a pose de referência"));
}

TEST_CASE("[0005-CA-12] the inspector of the animation shows nothing of a clip that the model shown does not "
          "have, also without the panel Animations") {
    InspectorsFixture fixture;
    mu::viewer::ModelViewer& viewer = fixture.Viewer();
    authoring::Selection& choice = fixture.shell.Choice();
    // Without the panel Animations, which takes back the choice of a clip of another model only in the frames
    // that draw it, the third clip of test/model stays chosen when the viewer shows test/other.
    fixture.Show(viewer_setup::kModelName);
    choice.Choose(*fixture.animationKind, 2);
    REQUIRE(viewer.Open(kOtherName).has_value());
    std::string shown = fixture.ShownText();
    INFO("what ImGui shows while test/other loads:\n", shown);
    CHECK(Shows(shown, "A animação escolhida não está no modelo na tela."));
    fixture.WaitForTheLoading();
    REQUIRE(viewer.ModelShown());
    REQUIRE(choice.Current().has_value());
    shown = fixture.ShownText();
    INFO("what ImGui shows with test/other:\n", shown);
    CHECK(Shows(shown, "A animação escolhida não está no modelo na tela."));
    CHECK_FALSE(Shows(shown, "Animação 3"));

    // A clip that the model shown has.
    choice.Choose(*fixture.animationKind, 0);
    shown = fixture.ShownText();
    INFO("what ImGui shows with the clip of test/other:\n", shown);
    CHECK(Shows(shown, "Animação 1 de 1 do modelo test/other"));
    CHECK(Shows(shown, "2 chaves"));

    // A value far beyond any clip.
    choice.Choose(*fixture.animationKind, std::numeric_limits<std::uint64_t>::max());
    shown = fixture.ShownText();
    CHECK(Shows(shown, "A animação escolhida não está no modelo na tela."));
}
