#include "Mu/Viewer/MonsterFigure.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/Characters/MonsterDrawing.hpp"
#include "Nexum/Core/Assert.hpp"

namespace mu::viewer {

namespace core = nexum::core;

namespace {

// "1 monster", "20 monsters".
[[nodiscard]] std::string CountOf(std::size_t count, std::string_view one, std::string_view many) {
    return std::to_string(count) + " " + std::string(count == 1 ? one : many);
}

// The models of the body of a character that `body` takes: the model of the player, with its textures in the
// folder of the player, and the parts of the body, with their textures in the folder of the body.
[[nodiscard]] core::Result<std::vector<FigureModel>> ModelsOfBody(const characters::CharactersData& data,
                                                                  const characters::MonsterBody& body) {
    auto playerFolder = assets::TextureFolderPathOf(data.player.textures);
    if (!playerFolder) {
        return tl::unexpected(playerFolder.error());
    }
    auto bodyFolder = assets::TextureFolderPathOf(body.textures);
    if (!bodyFolder) {
        return tl::unexpected(bodyFolder.error());
    }
    std::vector<FigureModel> models;
    models.reserve(1 + body.parts.size());
    models.push_back(FigureModel{.name = data.player.model, .textureFolders = {*playerFolder}});
    for (const std::string& part : body.parts) {
        models.push_back(FigureModel{.name = part, .textureFolders = {*bodyFolder}});
    }
    return models;
}

// The monster model at `model` in the data, with its textures in the folder that the data give.
[[nodiscard]] core::Result<std::vector<FigureModel>>
ModelsOfMonsterModel(const characters::CharactersData& data, const characters::Monster& monster,
                     std::size_t model) {
    if (model >= data.monsterModels.size()) {
        return core::MakeError("the monster " + monster.name + " takes the monster model " +
                               std::to_string(model) + ", but the data of the characters have " +
                               CountOf(data.monsterModels.size(), "monster model", "monster models"));
    }
    const characters::ModelInFolder& look = data.monsterModels[model].look;
    auto folder = assets::TextureFolderPathOf(look.textures);
    if (!folder) {
        return tl::unexpected(folder.error());
    }
    return std::vector<FigureModel>{FigureModel{.name = look.model, .textureFolders = {*folder}}};
}

} // namespace

core::Result<MonsterFigureRequest> MonsterFigure(const characters::CharactersData& data,
                                                 std::size_t monster) {
    if (monster >= data.monsters.size()) {
        return core::MakeError("the data of the characters have " +
                               CountOf(data.monsters.size(), "monster", "monsters") +
                               ", so there is no monster " + std::to_string(monster));
    }
    const characters::Monster& chosen = data.monsters[monster];
    const std::optional<assets::ModelLighting> lighting =
        assets::ViewerMonsterLighting(chosen.lookLevel, characters::GlowStrengthOfMonster(chosen));
    if (!lighting) {
        return core::MakeError("the monster " + chosen.name + " has the look level " +
                               std::to_string(chosen.lookLevel) + ", which has no known light");
    }
    const auto* body = std::get_if<characters::MonsterBody>(&chosen.figure);
    core::Result<std::vector<FigureModel>> models;
    if (body != nullptr) {
        models = ModelsOfBody(data, *body);
    } else {
        const auto* model = std::get_if<characters::MonsterModelIndex>(&chosen.figure);
        NEXUM_ASSERT(model != nullptr);
        models = ModelsOfMonsterModel(data, chosen, model->index);
    }
    if (!models) {
        return tl::unexpected(models.error());
    }
    return MonsterFigureRequest{
        .figure =
            FigureRequest{.name = chosen.name, .models = std::move(*models), .kind = FigureKind::Monster},
        .body = body != nullptr,
        .meshes = characters::MeshesOfMonster(chosen),
        .lighting = *lighting};
}

} // namespace mu::viewer
