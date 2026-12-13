#pragma once

// The inspector of a model in the shell of the authoring tools (CA-12 of slice 5; the plan, "A escolha e o
// Inspetor"), only in the development build: what the Inspector shows when a model is chosen. It shows the
// model of the model viewer, from what the converted cache and the viewer already have: its bones, with the
// names as the cache keeps them, each byte outside ASCII as %XX (decision 6 of the spec of slice 5, P-0029);
// its meshes, with the texture that the material names, the state the viewer draws them in
// (mu::assets::StateOfMesh) and the triangles; and the textures sent for it, with the name in the cache, the
// size and, under the pointer, a small image. The inspector draws with ImGui through the single header of the
// shell (Nexum/Authoring/Gui.hpp, ADR 0049), and its texts are in Portuguese, as the menu of the shell. The
// lists are counted from 1, as the panel Animations counts the clips.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "Mu/Viewer/ModelViewer.hpp"
#include "Nexum/Assets/ModelLoader.hpp"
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

    // Draws the model that the viewer opened last (ModelViewer::ModelName). The value of the choice, the
    // place of the model in the list of models (ModelsPanel), is not needed: the viewer shows one model at a
    // time, and the panel opens the model it chooses. While the model loads or waits, it says so; a model
    // that could not be opened, why (ModelViewer::Failure); and without one, that no model is shown. With the
    // model shown, its name, and three lists, open at first: the bones ("2. Bip01 (pai 1)", "(raiz)" for a
    // root,
    // "(vazio)" for an empty bone); the meshes, with the texture of the material, "(não está no cache)" when
    // the loader did not find it, the state ("opaco", "recortado e misturado", "brilho" or "fora do desenho")
    // and the triangles, or "nada a desenhar" for a mesh that was not sent; and the textures, with the name
    // in the cache and the size in pixels, whose line shows the small image while the pointer is on it. Only
    // the lines in sight of each list are drawn. After the first frame with a model, which makes room for the
    // places of its lines of textures, a frame asks for no memory (INV-13).
    void Draw(std::uint64_t value) override;

    // The middle of the line of the texture `texture`, counted from 0 in the order of LoadedModel::textures,
    // in the last frame that drew it, in pixels of the target of the shell, where the pointer shows its
    // image; nothing when the last frame did not draw it. The tests put the pointer there.
    [[nodiscard]] std::optional<nexum::core::Vec2> TextureMiddle(std::size_t texture) const noexcept;
    // How many lines of bones, meshes and textures the last Draw drew: those in sight, a line of each list
    // out of sight, which ImGui measures, and every line in a frame in which ImGui writes what it shows to a
    // log (ImGui::LogToClipboard).
    [[nodiscard]] std::size_t LinesDrawn() const noexcept { return m_linesDrawn; }

private:
    void DrawShown(const nexum::assets::LoadedModel& shown);
    void DrawBones(const nexum::assets::Model& model);
    void DrawMeshes(const nexum::assets::LoadedModel& shown);
    void DrawTextures(const nexum::assets::LoadedModel& shown);
    void DrawTexture(const nexum::assets::LoadedModel& shown, std::size_t texture);

    const ModelViewer* m_viewer;
    const nexum::render::TextureStore* m_textures;
    std::vector<std::optional<nexum::core::Vec2>> m_textureMiddles;
    std::size_t m_linesDrawn = 0;
};

} // namespace mu::viewer
