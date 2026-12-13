#include "Mu/Viewer/ModelInspector.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string_view>

#include "Mu/Assets/MeshDrawing.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Authoring/GuiTexture.hpp"
#include "Nexum/Render/MeshStore.hpp"

namespace mu::viewer {

namespace {

namespace render = nexum::render;
using nexum::assets::LoadedModel;

// A list of the inspector: a header that opens and closes it, open at first, and whose lines follow it
// without a tree under it.
constexpr ImGuiTreeNodeFlags kListFlags =
    ImGuiTreeNodeFlags_CollapsingHeader | ImGuiTreeNodeFlags_DefaultOpen;

// What the texture of a material says when the loader did not find it, and so the mesh shows the
// checkerboard.
constexpr const char* kNotInTheCache = " (não está no cache)";

[[nodiscard]] int LineCount(std::size_t count) noexcept {
    return static_cast<int>(std::min<std::size_t>(count, std::numeric_limits<int>::max()));
}

[[nodiscard]] const char* StateText(assets::MeshState state) noexcept {
    switch (state) {
    case assets::MeshState::LeftOut:
        return "fora do desenho";
    case assets::MeshState::Opaque:
        return "opaco";
    case assets::MeshState::CutAndBlend:
        return "recortado e misturado";
    case assets::MeshState::Glow:
        return "brilho";
    }
    return "?";
}

// "2. Bip01 (pai 1)", with the bones counted from 1.
void BoneText(std::size_t bone, const nexum::assets::ModelBone& data) {
    if (data.empty) {
        ImGui::Text("%zu. %s (vazio)", bone + 1, data.name.c_str());
    } else if (data.parent < 0) {
        ImGui::Text("%zu. %s (raiz)", bone + 1, data.name.c_str());
    } else {
        ImGui::Text("%zu. %s (pai %d)", bone + 1, data.name.c_str(), data.parent + 1);
    }
}

// "1. skin.jpg: opaco, 2 triângulos", with the meshes counted from 1.
void MeshText(const LoadedModel& shown, std::size_t mesh, assets::MeshState state) {
    const nexum::assets::ModelMesh& data = shown.model.meshes[mesh];
    const char* const texture = shown.model.materials[data.material].texture.c_str();
    const char* const whereabouts = shown.materials[data.material].found.empty() ? kNotInTheCache : "";
    if (shown.meshes[mesh] == render::MeshHandle{}) {
        ImGui::Text("%zu. %s%s: nada a desenhar", mesh + 1, texture, whereabouts);
        return;
    }
    const std::size_t triangles = data.indices.size() / 3;
    if (triangles == 1) {
        ImGui::Text("%zu. %s%s: %s, 1 triângulo", mesh + 1, texture, whereabouts, StateText(state));
    } else {
        ImGui::Text("%zu. %s%s: %s, %zu triângulos", mesh + 1, texture, whereabouts, StateText(state),
                    triangles);
    }
}

// The name in the cache of a texture sent for the model, which a material found.
[[nodiscard]] const char* NameOf(const LoadedModel& shown, render::TextureHandle texture) noexcept {
    for (const nexum::assets::MaterialTexture& material : shown.materials) {
        if (material.texture == texture && !material.found.empty()) {
            return material.found.c_str();
        }
    }
    return "?";
}

// The small image of a texture: its larger side kImageSide pixels, and the proportion of the texture.
[[nodiscard]] ImVec2 ImageSize(render::TextureSize size) noexcept {
    const auto width = static_cast<float>(size.width);
    const auto height = static_cast<float>(size.height);
    const float scale = ModelInspector::kImageSide / std::max(width, height);
    return ImVec2{width * scale, height * scale};
}

} // namespace

ModelInspector::ModelInspector(const ModelViewer& viewer, const render::TextureStore& textures)
    : m_viewer(&viewer), m_textures(&textures) {}

void ModelInspector::Draw(std::uint64_t /*value*/) {
    m_linesDrawn = 0;
    m_textureMiddles.clear();
    if (m_viewer->Loading()) {
        const std::string_view name = m_viewer->ModelName();
        ImGui::Text("Carregando o modelo %.*s...", static_cast<int>(name.size()), name.data());
        return;
    }
    if (const LoadedModel* const shown = m_viewer->Shown()) {
        DrawShown(*shown);
        return;
    }
    if (const std::optional<OpenFailure>& failure = m_viewer->Failure()) {
        ImGui::TextWrapped("O modelo %s não abriu: %s", failure->name.c_str(), failure->reason.c_str());
        return;
    }
    ImGui::TextUnformatted("Nenhum modelo na tela.");
}

void ModelInspector::DrawShown(const LoadedModel& shown) {
    const std::string_view name = m_viewer->ModelName();
    ImGui::Text("Modelo %.*s", static_cast<int>(name.size()), name.data());
    // The room was made by a model with as many textures or more, but for the first.
    m_textureMiddles.assign(shown.textures.size(), std::nullopt);
    DrawBones(shown.model);
    DrawMeshes(shown);
    DrawTextures(shown);
}

void ModelInspector::DrawBones(const nexum::assets::Model& model) {
    if (!ImGui::TreeNodeEx("bones", kListFlags, "Ossos (%zu)", model.bones.size())) {
        return;
    }
    // The clipper gives only the lines in sight.
    ImGuiListClipper clipper;
    clipper.Begin(LineCount(model.bones.size()));
    while (clipper.Step()) {
        for (int line = clipper.DisplayStart; line < clipper.DisplayEnd; ++line) {
            const auto bone = static_cast<std::size_t>(line);
            BoneText(bone, model.bones[bone]);
            ++m_linesDrawn;
        }
    }
}

void ModelInspector::DrawMeshes(const LoadedModel& shown) {
    const std::size_t count = shown.model.meshes.size();
    if (!ImGui::TreeNodeEx("meshes", kListFlags, "Malhas (%zu)", count)) {
        return;
    }
    // One for each mesh, while the model is shown.
    const std::span<const assets::MeshState> states = m_viewer->MeshStates();
    ImGuiListClipper clipper;
    clipper.Begin(LineCount(std::min(count, states.size())));
    while (clipper.Step()) {
        for (int line = clipper.DisplayStart; line < clipper.DisplayEnd; ++line) {
            const auto mesh = static_cast<std::size_t>(line);
            MeshText(shown, mesh, states[mesh]);
            ++m_linesDrawn;
        }
    }
}

void ModelInspector::DrawTextures(const LoadedModel& shown) {
    if (!ImGui::TreeNodeEx("textures", kListFlags, "Texturas (%zu)", shown.textures.size())) {
        return;
    }
    ImGuiListClipper clipper;
    clipper.Begin(LineCount(shown.textures.size()));
    while (clipper.Step()) {
        for (int line = clipper.DisplayStart; line < clipper.DisplayEnd; ++line) {
            DrawTexture(shown, static_cast<std::size_t>(line));
            ++m_linesDrawn;
        }
    }
}

void ModelInspector::DrawTexture(const LoadedModel& shown, std::size_t texture) {
    const render::TextureHandle handle = shown.textures[texture];
    const char* const name = NameOf(shown, handle);
    const std::optional<render::TextureSize> size = m_textures->SizeOf(handle);
    if (size) {
        ImGui::Text("%zu. %s: %u × %u", texture + 1, name, static_cast<unsigned>(size->width),
                    static_cast<unsigned>(size->height));
    } else {
        ImGui::Text("%zu. %s: tamanho desconhecido", texture + 1, name);
    }
    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    m_textureMiddles[texture] = nexum::core::Vec2{(min.x + max.x) / 2.0F, (min.y + max.y) / 2.0F};
    // The small image, at once, while the pointer is on the line.
    if (size && ImGui::IsItemHovered() && ImGui::BeginTooltip()) {
        ImGui::Image(ImTextureRef(static_cast<ImTextureID>(nexum::authoring::GuiTexture(handle))),
                     ImageSize(*size));
        ImGui::EndTooltip();
    }
}

std::optional<nexum::core::Vec2> ModelInspector::TextureMiddle(std::size_t texture) const noexcept {
    if (texture >= m_textureMiddles.size()) {
        return std::nullopt;
    }
    return m_textureMiddles[texture];
}

} // namespace mu::viewer
