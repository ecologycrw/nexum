#include "Mu/Viewer/ModelInspector.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string_view>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/Assets/MeshDrawing.hpp"
#include "Mu/Characters/CharactersData.hpp"
#include "Mu/Viewer/CharacterFigure.hpp"
#include "Mu/Viewer/ItemMiddle.hpp"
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

// What a figure is, as the texts of the inspector name it after "o": "o modelo", "o personagem", "o monstro".
[[nodiscard]] const char* KindName(FigureKind kind) noexcept {
    switch (kind) {
    case FigureKind::Model:
        break;
    case FigureKind::Character:
        return "personagem";
    case FigureKind::Monster:
        return "monstro";
    }
    return "modelo";
}

// The same, at the start of the name of the figure shown: "Modelo", "Personagem", "Monstro".
[[nodiscard]] const char* KindTitle(FigureKind kind) noexcept {
    switch (kind) {
    case FigureKind::Model:
        break;
    case FigureKind::Character:
        return "Personagem";
    case FigureKind::Monster:
        return "Monstro";
    }
    return "Modelo";
}

// The place of the body that a part of a form takes.
[[nodiscard]] const char* PartPlaceText(characters::BodyPart part) noexcept {
    switch (part) {
    case characters::BodyPart::Head:
        return "Cabeça";
    case characters::BodyPart::Armor:
        return "Armadura";
    case characters::BodyPart::Pants:
        return "Calça";
    case characters::BodyPart::Gloves:
        return "Luvas";
    case characters::BodyPart::Boots:
        break;
    }
    return "Botas";
}

// "1 malha", "2 malhas".
[[nodiscard]] const char* MeshesWord(std::size_t count) noexcept {
    return count == 1 ? "malha" : "malhas";
}

// How many things of a kind a model of a figure has, such as its meshes or its textures.
using CountOfModel = std::size_t (*)(const LoadedModel& model) noexcept;

[[nodiscard]] std::size_t MeshCount(const LoadedModel& model) noexcept {
    return model.model.meshes.size();
}

[[nodiscard]] std::size_t TextureCount(const LoadedModel& model) noexcept {
    return model.textures.size();
}

// How many things of a kind the models of a figure have, together.
[[nodiscard]] std::size_t TotalOf(std::span<const LoadedModel> models, CountOfModel count) noexcept {
    std::size_t total = 0;
    for (const LoadedModel& model : models) {
        total += count(model);
    }
    return total;
}

// A thing of the models of a figure, as a line of a list counts them: those of each model after those of the
// models before it. Its model, and its place among those of that model.
struct ThingOfModels {
    std::size_t model = 0;
    std::size_t thing = 0;
};

// The thing at `line`, which is less than TotalOf(models, count).
[[nodiscard]] ThingOfModels ThingAt(std::span<const LoadedModel> models, std::size_t line,
                                    CountOfModel count) noexcept {
    std::size_t model = 0;
    while (model + 1 < models.size() && line >= count(models[model])) {
        line -= count(models[model]);
        ++model;
    }
    return ThingOfModels{.model = model, .thing = line};
}

// The name in the cache of the model of a part, which the lines of its meshes and of its textures start with
// ("test/head, "), and nothing in a figure without parts.
struct PartOfLine {
    std::string_view name;
    const char* separator = "";
};

[[nodiscard]] PartOfLine PartOf(const LoadedModel& model, bool withParts) noexcept {
    if (!withParts) {
        return PartOfLine{.name = "", .separator = ""};
    }
    return PartOfLine{.name = assets::ModelNameOf(model.name), .separator = ", "};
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

// "1. skin.jpg: opaco, 2 triângulos", the mesh `mesh` of `model` at the line `line`, counted from 1, after
// its part, if any: "6. test/head, hair_r.jpg: brilho, 2 triângulos".
void MeshText(const LoadedModel& model, std::size_t line, std::size_t mesh, assets::MeshState state,
              const PartOfLine& part) {
    const nexum::assets::ModelMesh& data = model.model.meshes[mesh];
    const char* const texture = model.model.materials[data.material].texture.c_str();
    const char* const whereabouts = model.materials[data.material].found.empty() ? kNotInTheCache : "";
    const int partSize = static_cast<int>(part.name.size());
    const char* const partName = part.name.empty() ? "" : part.name.data();
    if (model.meshes[mesh] == render::MeshHandle{}) {
        ImGui::Text("%zu. %.*s%s%s%s: nada a desenhar", line + 1, partSize, partName, part.separator, texture,
                    whereabouts);
        return;
    }
    const std::size_t triangles = data.indices.size() / 3;
    if (triangles == 1) {
        ImGui::Text("%zu. %.*s%s%s%s: %s, 1 triângulo", line + 1, partSize, partName, part.separator, texture,
                    whereabouts, StateText(state));
    } else {
        ImGui::Text("%zu. %.*s%s%s%s: %s, %zu triângulos", line + 1, partSize, partName, part.separator,
                    texture, whereabouts, StateText(state), triangles);
    }
}

// The name in the cache of a texture sent for the model, which a material found.
[[nodiscard]] const char* NameOf(const LoadedModel& model, render::TextureHandle texture) noexcept {
    for (const nexum::assets::MaterialTexture& material : model.materials) {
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
        ImGui::Text("Carregando o %s %.*s...", KindName(m_viewer->Kind()), static_cast<int>(name.size()),
                    name.data());
        return;
    }
    if (const LoadedModel* const shown = m_viewer->Shown()) {
        DrawShown(*shown);
        return;
    }
    if (const std::optional<OpenFailure>& failure = m_viewer->Failure()) {
        ImGui::TextWrapped("O %s %s não abriu: %s", KindName(failure->kind), failure->name.c_str(),
                           failure->reason.c_str());
        return;
    }
    ImGui::TextUnformatted("Nenhum modelo na tela.");
}

void ModelInspector::DrawShown(const LoadedModel& shown) {
    const FigureKind kind = m_viewer->Kind();
    const std::string_view name = m_viewer->ModelName();
    ImGui::Text("%s %.*s", KindTitle(kind), static_cast<int>(name.size()), name.data());
    const std::span<const LoadedModel> figure = m_viewer->FigureModels();
    const std::span<const LoadedModel> drawn = m_viewer->DrawnModels();
    // A character and a body draw the meshes of their parts over the pose of the model shown, which draws
    // none; the other figures, the meshes of their one model.
    const bool withParts = drawn.size() < figure.size();
    if (kind != FigureKind::Model) {
        const std::string_view source = m_viewer->FigureSource();
        ImGui::TextWrapped("Fonte: %.*s", static_cast<int>(source.size()), source.data());
        const std::string_view posed = assets::ModelNameOf(shown.name);
        if (withParts) {
            ImGui::Text("Esqueleto: %.*s", static_cast<int>(posed.size()), posed.data());
        } else {
            ImGui::Text("Modelo: %.*s", static_cast<int>(posed.size()), posed.data());
        }
    }
    // The room was made by a figure with as many textures or more, but for the first.
    m_textureMiddles.assign(TotalOf(figure, TextureCount), std::nullopt);
    DrawBones(shown.model);
    if (withParts) {
        DrawParts(drawn, kind);
    }
    DrawMeshes(drawn, withParts);
    DrawTextures(figure, withParts);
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

void ModelInspector::DrawParts(std::span<const LoadedModel> parts, FigureKind kind) {
    if (!ImGui::TreeNodeEx("parts", kListFlags, "Peças (%zu)", parts.size())) {
        return;
    }
    // The parts of a character are those of its form, in the order of the drawing; those of a body take no
    // place of a form.
    const bool ofForm = kind == FigureKind::Character && parts.size() == kPartDrawingOrder.size();
    ImGuiListClipper clipper;
    clipper.Begin(LineCount(parts.size()));
    while (clipper.Step()) {
        for (int line = clipper.DisplayStart; line < clipper.DisplayEnd; ++line) {
            const auto part = static_cast<std::size_t>(line);
            const std::string_view name = assets::ModelNameOf(parts[part].name);
            const std::size_t meshes = MeshCount(parts[part]);
            if (ofForm) {
                ImGui::Text("%zu. %s: %.*s (%zu %s)", part + 1, PartPlaceText(kPartDrawingOrder[part]),
                            static_cast<int>(name.size()), name.data(), meshes, MeshesWord(meshes));
            } else {
                ImGui::Text("%zu. %.*s (%zu %s)", part + 1, static_cast<int>(name.size()), name.data(),
                            meshes, MeshesWord(meshes));
            }
            ++m_linesDrawn;
        }
    }
}

void ModelInspector::DrawMeshes(std::span<const LoadedModel> drawn, bool withParts) {
    const std::size_t count = TotalOf(drawn, MeshCount);
    if (!ImGui::TreeNodeEx("meshes", kListFlags, "Malhas (%zu)", count)) {
        return;
    }
    // One for each mesh drawn, in the same order, while the figure is shown.
    const std::span<const assets::MeshState> states = m_viewer->MeshStates();
    ImGuiListClipper clipper;
    clipper.Begin(LineCount(std::min(count, states.size())));
    while (clipper.Step()) {
        for (int line = clipper.DisplayStart; line < clipper.DisplayEnd; ++line) {
            const auto mesh = static_cast<std::size_t>(line);
            const ThingOfModels place = ThingAt(drawn, mesh, MeshCount);
            const LoadedModel& model = drawn[place.model];
            MeshText(model, mesh, place.thing, states[mesh], PartOf(model, withParts));
            ++m_linesDrawn;
        }
    }
}

void ModelInspector::DrawTextures(std::span<const LoadedModel> figure, bool withParts) {
    const std::size_t count = m_textureMiddles.size();
    if (!ImGui::TreeNodeEx("textures", kListFlags, "Texturas (%zu)", count)) {
        return;
    }
    ImGuiListClipper clipper;
    clipper.Begin(LineCount(count));
    while (clipper.Step()) {
        for (int line = clipper.DisplayStart; line < clipper.DisplayEnd; ++line) {
            const auto texture = static_cast<std::size_t>(line);
            const ThingOfModels place = ThingAt(figure, texture, TextureCount);
            DrawTexture(figure[place.model], texture, place.thing, withParts);
            ++m_linesDrawn;
        }
    }
}

void ModelInspector::DrawTexture(const LoadedModel& model, std::size_t line, std::size_t texture,
                                 bool withParts) {
    const render::TextureHandle handle = model.textures[texture];
    const char* const name = NameOf(model, handle);
    const std::optional<render::TextureSize> size = m_textures->SizeOf(handle);
    const PartOfLine part = PartOf(model, withParts);
    const int partSize = static_cast<int>(part.name.size());
    const char* const partName = part.name.empty() ? "" : part.name.data();
    if (size) {
        ImGui::Text("%zu. %.*s%s%s: %u × %u", line + 1, partSize, partName, part.separator, name,
                    static_cast<unsigned>(size->width), static_cast<unsigned>(size->height));
    } else {
        ImGui::Text("%zu. %.*s%s%s: tamanho desconhecido", line + 1, partSize, partName, part.separator,
                    name);
    }
    m_textureMiddles[line] = LastItemMiddle();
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
