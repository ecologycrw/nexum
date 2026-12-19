#include "Mu/Viewer/CharacterFigure.hpp"

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"

namespace mu::viewer {

namespace core = nexum::core;

namespace {

// "1 form", "3 forms".
[[nodiscard]] std::string CountOf(std::size_t count, std::string_view one, std::string_view many) {
    return std::to_string(count) + " " + std::string(count == 1 ? one : many);
}

} // namespace

core::Result<FigureRequest> CharacterFigure(const characters::CharactersData& data,
                                            std::size_t characterClass, std::size_t form) {
    if (characterClass >= data.classes.size()) {
        return core::MakeError("the data of the characters have " +
                               CountOf(data.classes.size(), "class", "classes") + ", so there is no class " +
                               std::to_string(characterClass));
    }
    const characters::CharacterClass& chosen = data.classes[characterClass];
    if (form >= chosen.forms.size()) {
        return core::MakeError("the class " + chosen.id + " has " +
                               CountOf(chosen.forms.size(), "form", "forms") + ", so there is no form " +
                               std::to_string(form));
    }
    auto folder = assets::TextureFolderPathOf(data.player.textures);
    if (!folder) {
        return tl::unexpected(folder.error());
    }
    const characters::ClassForm& shape = chosen.forms[form];
    FigureRequest figure{.name = shape.name, .models = {}, .kind = FigureKind::Character};
    figure.models.reserve(1 + kPartDrawingOrder.size());
    figure.models.push_back(FigureModel{.name = data.player.model, .textureFolders = {*folder}});
    for (const characters::BodyPart part : kPartDrawingOrder) {
        figure.models.push_back(
            FigureModel{.name = shape.parts[static_cast<std::size_t>(part)], .textureFolders = {*folder}});
    }
    return figure;
}

} // namespace mu::viewer
