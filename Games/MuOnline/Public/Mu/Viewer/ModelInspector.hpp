#pragma once

// The inspector of a model in the shell of the authoring tools (CA-12 of slice 5; the plan, "A escolha e o
// Inspetor"), only in the development build: what the Inspector shows when a model is chosen. It shows the
// model of the model viewer, from what the converted cache and the viewer already have: its bones, with the
// names as the cache keeps them, each byte outside ASCII as %XX (decision 6 of the spec of slice 5, P-0029);
// its meshes, with the texture that the material names, the state the viewer draws them in
// (mu::assets::StateOfMesh) and the triangles; and the textures sent for it, with the name in the cache, the
// size and, under the pointer, a small image. Since slice 6, it is the inspector of the figure that the
// viewer shows (CA-08 of slice 6; the plan, "Os painéis"), which the panels Characters and Monsters choose
// too: a character or a monster shows also where its data come from (ModelViewer::FigureSource), the model
// whose bones give the pose, and, for a character or a body over the skeleton of the player, its parts, in
// the order the viewer draws them (kPartDrawingOrder for a character), whose meshes and textures fill the
// lists, each with its part. The inspector draws with ImGui through the single header of the shell
// (Nexum/Authoring/Gui.hpp, ADR 0049), and its texts are in Portuguese, as the menu of the shell. The lists
// are counted from 1, as the panel Animations counts the clips.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "Mu/Viewer/FigureOpening.hpp"
#include "Mu/Viewer/ModelViewer.hpp"
#include "Nexum/AssetLoading/ModelLoader.hpp"
#include "Nexum/Authoring/Inspector.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Render/TextureStore.hpp"

namespace mu::viewer {

class ModelInspector final : public nexum::authoring::Inspector {
public:
    // The larger side of the small image of a texture, in pixels; the other keeps the proportion.
    static constexpr float kImageSide = 128.0F;

    // `viewer` and `textures`, the store where the loader of the viewer sends the textures, must outlive the
    // inspector.
    ModelInspector(const ModelViewer& viewer, const nexum::render::TextureStore& textures);

    // Draws the figure that the viewer opened last (ModelViewer::ModelName and Kind). The value of the
    // choice, the place of the model in the list of models (ModelsPanel), or of the figure in its panel, is
    // not needed: the viewer shows one figure at a time, and the panel opens the figure it chooses. While the
    // figure loads or waits, it says so ("Carregando o personagem Dark Knight..."); a figure that could not
    // be opened, why (ModelViewer::Failure: "O monstro Spider não abriu: ..."); and without one, that no
    // model is shown. With the figure shown, what it is and its name ("Modelo monster/monster01", "Personagem
    // Dark Knight", "Monstro Spider"); for a character or a monster, the source of its data ("Fonte: ...")
    // and the model whose bones give the pose ("Esqueleto: player/player" over parts, or "Modelo:
    // monster/monster10"); and the lists, open at first: the bones of that model ("2. Bip01 (pai 1)",
    // "(raiz)" for a root,
    // "(vazio)" for an empty bone); the parts of a character or of a body, with the place of the body of each
    // part of a character, its model and its meshes ("5. Cabeça: player/helmclass01 (2 malhas)"); the meshes
    // drawn (ModelViewer::DrawnModels), after the model of each when the figure has parts, with the texture
    // of the material, "(não está no cache)" when the loader did not find it, the state ("opaco", "recortado
    // e misturado", "brilho" or "fora do desenho", as ModelViewer::MeshStates gives it, with the meshes that
    // the data of a monster hide and make glow) and the triangles, or "nada a desenhar" for a mesh that was
    // not sent; and the textures sent for the figure, after the model of each when the figure has parts, with
    // the name in the cache and the size in pixels, whose line shows the small image while the pointer is on
    // it. A loose model shows what it showed in slice 5. Only the lines in sight of each list are drawn.
    // After the first frame with a figure, which makes room for the places of its lines of textures, a frame
    // asks for no memory (INV-13).
    void Draw(std::uint64_t value) override;

    // The middle of the line of the texture `texture`, counted from 0 in the order of the textures of the
    // figure, those of each model (LoadedModel::textures) after those of the models before it
    // (ModelViewer::FigureModels), in the last frame that drew it, in pixels of the target of the shell,
    // where the pointer shows its image; nothing when the last frame did not draw it. The tests put the
    // pointer there.
    [[nodiscard]] std::optional<nexum::core::Vec2> TextureMiddle(std::size_t texture) const noexcept;
    // How many lines of bones, parts, meshes and textures the last Draw drew: those in sight, a line of each
    // list out of sight, which ImGui measures, and every line in a frame in which ImGui writes what it shows
    // to a log (ImGui::LogToClipboard).
    [[nodiscard]] std::size_t LinesDrawn() const noexcept { return m_linesDrawn; }

private:
    void DrawShown(const nexum::asset_loading::LoadedModel& shown);
    void DrawBones(const nexum::assets::Model& model);
    // The parts of a character or of a body, whose meshes are drawn over the pose.
    void DrawParts(std::span<const nexum::asset_loading::LoadedModel> parts, FigureKind kind);
    // The meshes of `drawn`, with the model of each when `withParts`.
    void DrawMeshes(std::span<const nexum::asset_loading::LoadedModel> drawn, bool withParts);
    // The textures of `figure`, with the model of each when `withParts`.
    void DrawTextures(std::span<const nexum::asset_loading::LoadedModel> figure, bool withParts);
    // The line `line` of the textures: the texture `texture` of `model`.
    void DrawTexture(const nexum::asset_loading::LoadedModel& model, std::size_t line, std::size_t texture,
                     bool withParts);

    const ModelViewer* m_viewer;
    const nexum::render::TextureStore* m_textures;
    std::vector<std::optional<nexum::core::Vec2>> m_textureMiddles;
    std::size_t m_linesDrawn = 0;
};

} // namespace mu::viewer
