#include "Mu/Characters/CharactersData.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/Assets/MeshDrawing.hpp"
#include "Nexum/Core/Json.hpp"

namespace mu::characters {

namespace {

using nexum::animation::ClipEnd;
using nexum::core::Error;
using nexum::core::JsonKind;
using nexum::core::JsonMember;
using nexum::core::JsonValue;
using nexum::core::MakeError;
using nexum::core::Result;

// The largest number of 2 bytes. The clips and the meshes of a model are counted in 2 bytes (the format of
// the models, Nexum/Assets/Model.hpp), and the number of a monster comes in 2 bytes in the packets of the
// server (mu::world::WorldEvent). The level of a monster is kept in 2 bytes too: a limit of the Nexum, far
// above the levels of the knowledge center.
constexpr std::int64_t kMostOfTwoBytes = std::numeric_limits<std::uint16_t>::max();
// The largest number of a byte, where the look level is kept.
constexpr std::int64_t kMostOfOneByte = std::numeric_limits<std::uint8_t>::max();

// The strongest glow: the strength follows the alpha of the object, which goes up to 1 (the spec of the light
// and the materials of the models, section 7).
constexpr double kStrongestGlow = 1.0;

// The fields of each object of the format.
constexpr std::array<std::string_view, 6> kRootFields{"format",  "player",        "playerActions",
                                                      "classes", "monsterModels", "monsters"};
constexpr std::array<std::string_view, 2> kPlayerFields{"model", "textures"};
constexpr std::array<std::string_view, 5> kPlayerActionFields{"action", "speed", "end", "bonus", "source"};
constexpr std::array<std::string_view, 7> kClassFields{"id",        "states", "walkSpeed", "runSpeed",
                                                       "hairPulse", "forms",  "source"};
// In the order of ClassState.
constexpr std::array<std::string_view, kClassStateCount> kClassStates{"idle",  "walk",  "run",
                                                                      "punch", "shock", "death"};
constexpr std::array<std::string_view, 2> kFormFields{"name", "parts"};
// In the order of BodyPart.
constexpr std::array<std::string_view, kBodyPartCount> kBodyParts{"head", "armor", "pants", "gloves",
                                                                  "boots"};
constexpr std::array<std::string_view, 5> kMonsterModelFields{"id", "model", "textures", "actions", "source"};
constexpr std::array<std::string_view, 2> kActionFields{"speed", "end"};
constexpr std::array<std::string_view, 11> kMonsterFields{
    "number",     "name",     "map",          "level",     "model", "body",
    "hiddenMesh", "glowMesh", "glowStrength", "lookLevel", "source"};
constexpr std::array<std::string_view, 4> kBodyFields{"class", "parts", "textures", "states"};
// In the order of BodyState.
constexpr std::array<std::string_view, kBodyStateCount> kBodyStates{"idle",    "safeIdle", "walk",  "run",
                                                                    "attack1", "attack2",  "shock", "appear"};
// The fields of a monster that only a monster model has.
constexpr std::array<std::string_view, 3> kMeshFields{"hiddenMesh", "glowMesh", "glowStrength"};

// A value of the text and the path of the field that holds it, as a refusal says it: monsters[3].glowMesh.
// The path of the root is empty.
struct Field {
    JsonValue value;
    std::string path;
};

// The place in its list of each thing already read, by the number or the id that the other parts use.
template <typename Key>
using PlaceBy = std::unordered_map<Key, std::size_t>;

// What the parts of the text name in the parts read before them.
struct Names {
    PlaceBy<std::uint16_t> actions;
    PlaceBy<std::string> classes;
    PlaceBy<std::string> monsterModels;
};

[[nodiscard]] tl::unexpected<Error> Refuse(const std::string& path, std::string_view reason) {
    return MakeError((path.empty() ? std::string("the root") : path) + ": " + std::string(reason));
}

[[nodiscard]] std::string MemberPath(const std::string& object, std::string_view name) {
    return object.empty() ? std::string(name) : object + "." + std::string(name);
}

[[nodiscard]] std::string ItemPath(const std::string& list, std::size_t index) {
    return list + "[" + std::to_string(index) + "]";
}

[[nodiscard]] std::string_view KindName(JsonKind kind) noexcept {
    switch (kind) {
    case JsonKind::Null:
        return "null";
    case JsonKind::Boolean:
        return "true or false";
    case JsonKind::Number:
        return "a number";
    case JsonKind::Text:
        return "a text";
    case JsonKind::List:
        return "a list";
    case JsonKind::Object:
        return "an object";
    }
    return "a value";
}

[[nodiscard]] Result<void> CheckKind(const Field& field, JsonKind kind) {
    if (field.value.Kind() == kind) {
        return {};
    }
    return Refuse(field.path,
                  "is " + std::string(KindName(field.value.Kind())) + ", not " + std::string(KindName(kind)));
}

// An object whose fields are all in `known`.
[[nodiscard]] Result<void> CheckObject(const Field& field, std::span<const std::string_view> known) {
    if (auto kind = CheckKind(field, JsonKind::Object); !kind) {
        return kind;
    }
    for (const JsonMember member : field.value.Members()) {
        if (std::ranges::find(known, member.name) == known.end()) {
            return Refuse(MemberPath(field.path, member.name), "is not a field of the format");
        }
    }
    return {};
}

[[nodiscard]] std::optional<Field> OptionalMember(const Field& object, std::string_view name) {
    const auto value = object.value.Member(name);
    if (!value) {
        return std::nullopt;
    }
    return Field{.value = *value, .path = MemberPath(object.path, name)};
}

[[nodiscard]] Result<Field> MemberOf(const Field& object, std::string_view name) {
    auto member = OptionalMember(object, name);
    if (!member) {
        return Refuse(MemberPath(object.path, name), "is missing");
    }
    return std::move(*member);
}

// The member `name` of `object`, read by `read`.
template <typename Read>
[[nodiscard]] auto ReadMember(const Field& object, std::string_view name, Read read)
    -> decltype(read(std::declval<const Field&>())) {
    auto member = MemberOf(object, name);
    if (!member) {
        return tl::unexpected(member.error());
    }
    return read(*member);
}

// The items of a list, each read by `readItem` from its field and its place.
template <typename Item, typename ReadItem>
[[nodiscard]] Result<std::vector<Item>> ReadList(const Field& field, ReadItem readItem) {
    if (auto kind = CheckKind(field, JsonKind::List); !kind) {
        return tl::unexpected(kind.error());
    }
    std::vector<Item> items;
    items.reserve(field.value.Items().size());
    for (const JsonValue value : field.value.Items()) {
        const std::size_t index = items.size();
        auto item = readItem(Field{.value = value, .path = ItemPath(field.path, index)}, index);
        if (!item) {
            return tl::unexpected(item.error());
        }
        items.push_back(std::move(*item));
    }
    return items;
}

// Keeps the place of `key`, the `what` of the item at `place` of the list `list`, read from the field at
// `path`; refuses it when an item before has it.
template <typename Key>
[[nodiscard]] Result<void> KeepOnce(PlaceBy<Key>& places, const Key& key, std::size_t place,
                                    const std::string& path, const std::string& list,
                                    const std::string& what) {
    const auto [kept, added] = places.try_emplace(key, place);
    if (!added) {
        return Refuse(path, "the " + what + " is already at " + ItemPath(list, kept->second));
    }
    return {};
}

[[nodiscard]] Result<std::string> ReadText(const Field& field) {
    if (auto kind = CheckKind(field, JsonKind::Text); !kind) {
        return tl::unexpected(kind.error());
    }
    return std::string(field.value.AsText().value_or(std::string_view()));
}

// A text with some character other than a space, as a source, an id and a name.
[[nodiscard]] Result<std::string> ReadFilledText(const Field& field) {
    auto text = ReadText(field);
    if (text && text->find_first_not_of(" \t\n\r") == std::string::npos) {
        return Refuse(field.path, "is empty");
    }
    return text;
}

[[nodiscard]] Result<bool> ReadBoolean(const Field& field) {
    if (auto kind = CheckKind(field, JsonKind::Boolean); !kind) {
        return tl::unexpected(kind.error());
    }
    return field.value.AsBoolean().value_or(false);
}

// A number written as a whole number, from 0 to `most`.
[[nodiscard]] Result<std::int64_t> ReadWholeNumber(const Field& field, std::int64_t most) {
    if (auto kind = CheckKind(field, JsonKind::Number); !kind) {
        return tl::unexpected(kind.error());
    }
    const double number = field.value.AsNumber().value_or(0.0);
    if (number < 0.0 || number > static_cast<double>(most)) {
        return Refuse(field.path, "is outside 0 to " + std::to_string(most));
    }
    const auto whole = field.value.AsInteger();
    if (!whole) {
        return Refuse(field.path, "is not written as a whole number");
    }
    return *whole;
}

[[nodiscard]] Result<std::uint16_t> ReadTwoByteNumber(const Field& field) {
    auto number = ReadWholeNumber(field, kMostOfTwoBytes);
    if (!number) {
        return tl::unexpected(number.error());
    }
    return static_cast<std::uint16_t>(*number);
}

// A number from 0 to `most`, which is a whole number.
[[nodiscard]] Result<float> ReadNumberUpTo(const Field& field, double most) {
    if (auto kind = CheckKind(field, JsonKind::Number); !kind) {
        return tl::unexpected(kind.error());
    }
    const double number = field.value.AsNumber().value_or(0.0);
    if (number < 0.0 || number > most) {
        return Refuse(field.path, "is outside 0 to " + std::to_string(static_cast<std::int64_t>(most)));
    }
    return static_cast<float>(number);
}

[[nodiscard]] Result<float> ReadSpeed(const Field& field) {
    return ReadNumberUpTo(field, kFastestActionSpeed);
}

[[nodiscard]] Result<float> ReadGlowStrength(const Field& field) {
    return ReadNumberUpTo(field, kStrongestGlow);
}

[[nodiscard]] Result<ClipEnd> ReadEnd(const Field& field) {
    auto text = ReadText(field);
    if (!text) {
        return tl::unexpected(text.error());
    }
    if (*text == "repeat") {
        return ClipEnd::Repeat;
    }
    if (*text == "stop") {
        return ClipEnd::StopAtEnd;
    }
    return Refuse(field.path, "is neither repeat nor stop");
}

[[nodiscard]] Result<SpeedBonus> ReadBonus(const Field& field) {
    auto text = ReadText(field);
    if (!text) {
        return tl::unexpected(text.error());
    }
    if (*text == "none") {
        return SpeedBonus::None;
    }
    if (*text == "attack") {
        return SpeedBonus::Attack;
    }
    return Refuse(field.path, "is neither none nor attack");
}

// The name of a model that makes a path of the cache.
[[nodiscard]] Result<std::string> ReadModelName(const Field& field) {
    auto name = ReadText(field);
    if (!name) {
        return name;
    }
    if (auto path = mu::assets::ModelPathOfName(*name, "the field"); !path) {
        return Refuse(field.path, path.error().message);
    }
    return name;
}

// The name of a folder of textures that makes a path of the cache.
[[nodiscard]] Result<std::string> ReadTextureFolder(const Field& field) {
    auto name = ReadText(field);
    if (!name) {
        return name;
    }
    if (auto path = mu::assets::TextureFolderPathOf(*name); !path) {
        return Refuse(field.path, path.error().message);
    }
    return name;
}

[[nodiscard]] Result<ModelInFolder> ReadPlayerModel(const Field& field) {
    if (auto object = CheckObject(field, kPlayerFields); !object) {
        return tl::unexpected(object.error());
    }
    auto model = ReadMember(field, "model", ReadModelName);
    if (!model) {
        return tl::unexpected(model.error());
    }
    auto textures = ReadMember(field, "textures", ReadTextureFolder);
    if (!textures) {
        return tl::unexpected(textures.error());
    }
    return ModelInFolder{.model = std::move(*model), .textures = std::move(*textures)};
}

// The speed and the end of an action, members of `object`.
[[nodiscard]] Result<ActionTiming> ReadTiming(const Field& object) {
    auto speed = ReadMember(object, "speed", ReadSpeed);
    if (!speed) {
        return tl::unexpected(speed.error());
    }
    auto end = ReadMember(object, "end", ReadEnd);
    if (!end) {
        return tl::unexpected(end.error());
    }
    return ActionTiming{.speed = *speed, .end = *end};
}

[[nodiscard]] Result<PlayerAction> ReadPlayerAction(const Field& field) {
    if (auto object = CheckObject(field, kPlayerActionFields); !object) {
        return tl::unexpected(object.error());
    }
    auto action = ReadMember(field, "action", ReadTwoByteNumber);
    if (!action) {
        return tl::unexpected(action.error());
    }
    auto timing = ReadTiming(field);
    if (!timing) {
        return tl::unexpected(timing.error());
    }
    auto bonus = ReadMember(field, "bonus", ReadBonus);
    if (!bonus) {
        return tl::unexpected(bonus.error());
    }
    auto source = ReadMember(field, "source", ReadFilledText);
    if (!source) {
        return tl::unexpected(source.error());
    }
    return PlayerAction{.action = *action, .timing = *timing, .bonus = *bonus, .source = std::move(*source)};
}

[[nodiscard]] Result<std::vector<PlayerAction>> ReadPlayerActions(const Field& field, Names& names) {
    return ReadList<PlayerAction>(field, [&](const Field& item, std::size_t index) -> Result<PlayerAction> {
        auto action = ReadPlayerAction(item);
        if (!action) {
            return action;
        }
        if (auto once = KeepOnce(names.actions, action->action, index, MemberPath(item.path, "action"),
                                 field.path, "action " + std::to_string(action->action));
            !once) {
            return tl::unexpected(once.error());
        }
        return action;
    });
}

// The action of a state, which is in playerActions.
[[nodiscard]] Result<std::uint16_t> ReadStateAction(const Field& field, const Names& names) {
    auto action = ReadTwoByteNumber(field);
    if (action && !names.actions.contains(*action)) {
        return Refuse(field.path, "the action " + std::to_string(*action) + " is not in playerActions");
    }
    return action;
}

// The action of each state of `states`, in their order, from an object with exactly these fields.
template <std::size_t Count>
[[nodiscard]] Result<std::array<std::uint16_t, Count>>
ReadStates(const Field& field, const std::array<std::string_view, Count>& states, const Names& names) {
    if (auto object = CheckObject(field, states); !object) {
        return tl::unexpected(object.error());
    }
    std::array<std::uint16_t, Count> actions{};
    for (std::size_t state = 0; state < Count; ++state) {
        auto action = ReadMember(field, states[state],
                                 [&](const Field& member) { return ReadStateAction(member, names); });
        if (!action) {
            return tl::unexpected(action.error());
        }
        actions[state] = *action;
    }
    return actions;
}

[[nodiscard]] Result<std::array<std::string, kBodyPartCount>> ReadParts(const Field& field) {
    if (auto object = CheckObject(field, kBodyParts); !object) {
        return tl::unexpected(object.error());
    }
    std::array<std::string, kBodyPartCount> parts;
    for (std::size_t part = 0; part < kBodyPartCount; ++part) {
        auto model = ReadMember(field, kBodyParts[part], ReadModelName);
        if (!model) {
            return tl::unexpected(model.error());
        }
        parts[part] = std::move(*model);
    }
    return parts;
}

[[nodiscard]] Result<ClassForm> ReadForm(const Field& field) {
    if (auto object = CheckObject(field, kFormFields); !object) {
        return tl::unexpected(object.error());
    }
    auto name = ReadMember(field, "name", ReadFilledText);
    if (!name) {
        return tl::unexpected(name.error());
    }
    auto parts = ReadMember(field, "parts", ReadParts);
    if (!parts) {
        return tl::unexpected(parts.error());
    }
    return ClassForm{.name = std::move(*name), .parts = std::move(*parts)};
}

[[nodiscard]] Result<std::vector<ClassForm>> ReadForms(const Field& field) {
    if (auto kind = CheckKind(field, JsonKind::List); !kind) {
        return tl::unexpected(kind.error());
    }
    if (const std::size_t count = field.value.Items().size(); count == 0 || count > kMostClassForms) {
        return Refuse(field.path, "has " + std::to_string(count) + " forms, but a class has 1 to " +
                                      std::to_string(kMostClassForms));
    }
    return ReadList<ClassForm>(field,
                               [](const Field& item, std::size_t /*index*/) { return ReadForm(item); });
}

// The speeds of the walk and of the run of a class.
[[nodiscard]] Result<void> ReadClassSpeeds(const Field& field, CharacterClass& read) {
    auto walk = ReadMember(field, "walkSpeed", ReadSpeed);
    if (!walk) {
        return tl::unexpected(walk.error());
    }
    auto run = ReadMember(field, "runSpeed", ReadSpeed);
    if (!run) {
        return tl::unexpected(run.error());
    }
    read.walkSpeed = *walk;
    read.runSpeed = *run;
    return {};
}

[[nodiscard]] Result<CharacterClass> ReadClass(const Field& field, const Names& names) {
    if (auto object = CheckObject(field, kClassFields); !object) {
        return tl::unexpected(object.error());
    }
    CharacterClass read;
    auto id = ReadMember(field, "id", ReadFilledText);
    if (!id) {
        return tl::unexpected(id.error());
    }
    auto states = ReadMember(field, "states",
                             [&](const Field& member) { return ReadStates(member, kClassStates, names); });
    if (!states) {
        return tl::unexpected(states.error());
    }
    if (auto speeds = ReadClassSpeeds(field, read); !speeds) {
        return tl::unexpected(speeds.error());
    }
    auto hairPulse = ReadMember(field, "hairPulse", ReadBoolean);
    if (!hairPulse) {
        return tl::unexpected(hairPulse.error());
    }
    auto forms = ReadMember(field, "forms", ReadForms);
    if (!forms) {
        return tl::unexpected(forms.error());
    }
    auto source = ReadMember(field, "source", ReadFilledText);
    if (!source) {
        return tl::unexpected(source.error());
    }
    read.id = std::move(*id);
    read.states = *states;
    read.hairPulse = *hairPulse;
    read.forms = std::move(*forms);
    read.source = std::move(*source);
    return read;
}

[[nodiscard]] Result<std::vector<CharacterClass>> ReadClasses(const Field& field, Names& names) {
    return ReadList<CharacterClass>(
        field, [&](const Field& item, std::size_t index) -> Result<CharacterClass> {
            auto read = ReadClass(item, names);
            if (!read) {
                return read;
            }
            if (auto once = KeepOnce(names.classes, read->id, index, MemberPath(item.path, "id"), field.path,
                                     "id '" + read->id + "'");
                !once) {
                return tl::unexpected(once.error());
            }
            return read;
        });
}

// The 7 actions of a monster model, from a list with exactly 7.
[[nodiscard]] Result<std::array<ActionTiming, kMonsterActionCount>> ReadMonsterActions(const Field& field) {
    if (auto kind = CheckKind(field, JsonKind::List); !kind) {
        return tl::unexpected(kind.error());
    }
    if (const std::size_t count = field.value.Items().size(); count != kMonsterActionCount) {
        return Refuse(field.path, "has " + std::to_string(count) + " actions, but a monster model has " +
                                      std::to_string(kMonsterActionCount));
    }
    auto read =
        ReadList<ActionTiming>(field, [](const Field& item, std::size_t /*index*/) -> Result<ActionTiming> {
            if (auto object = CheckObject(item, kActionFields); !object) {
                return tl::unexpected(object.error());
            }
            return ReadTiming(item);
        });
    if (!read) {
        return tl::unexpected(read.error());
    }
    std::array<ActionTiming, kMonsterActionCount> actions{};
    std::ranges::copy(*read, actions.begin());
    return actions;
}

[[nodiscard]] Result<MonsterModel> ReadMonsterModel(const Field& field) {
    if (auto object = CheckObject(field, kMonsterModelFields); !object) {
        return tl::unexpected(object.error());
    }
    auto id = ReadMember(field, "id", ReadFilledText);
    if (!id) {
        return tl::unexpected(id.error());
    }
    auto model = ReadMember(field, "model", ReadModelName);
    if (!model) {
        return tl::unexpected(model.error());
    }
    auto textures = ReadMember(field, "textures", ReadTextureFolder);
    if (!textures) {
        return tl::unexpected(textures.error());
    }
    auto actions = ReadMember(field, "actions", ReadMonsterActions);
    if (!actions) {
        return tl::unexpected(actions.error());
    }
    auto source = ReadMember(field, "source", ReadFilledText);
    if (!source) {
        return tl::unexpected(source.error());
    }
    return MonsterModel{.id = std::move(*id),
                        .look = ModelInFolder{.model = std::move(*model), .textures = std::move(*textures)},
                        .actions = *actions,
                        .source = std::move(*source)};
}

[[nodiscard]] Result<std::vector<MonsterModel>> ReadMonsterModels(const Field& field, Names& names) {
    return ReadList<MonsterModel>(field, [&](const Field& item, std::size_t index) -> Result<MonsterModel> {
        auto read = ReadMonsterModel(item);
        if (!read) {
            return read;
        }
        if (auto once = KeepOnce(names.monsterModels, read->id, index, MemberPath(item.path, "id"),
                                 field.path, "id '" + read->id + "'");
            !once) {
            return tl::unexpected(once.error());
        }
        return read;
    });
}

// The place of what `field` names among those of `places`, a `what`.
[[nodiscard]] Result<std::size_t> ReadNamed(const Field& field, const PlaceBy<std::string>& places,
                                            std::string_view what) {
    auto name = ReadText(field);
    if (!name) {
        return tl::unexpected(name.error());
    }
    const auto place = places.find(*name);
    if (place == places.end()) {
        return Refuse(field.path, "no " + std::string(what) + " has the id '" + *name + "'");
    }
    return place->second;
}

// The models of a body: at least one.
[[nodiscard]] Result<std::vector<std::string>> ReadBodyParts(const Field& field) {
    if (auto kind = CheckKind(field, JsonKind::List); !kind) {
        return tl::unexpected(kind.error());
    }
    if (field.value.Items().empty()) {
        return Refuse(field.path, "has 0 models, but a body has at least 1");
    }
    return ReadList<std::string>(
        field, [](const Field& item, std::size_t /*index*/) { return ReadModelName(item); });
}

[[nodiscard]] Result<MonsterBody> ReadBody(const Field& field, const Names& names) {
    if (auto object = CheckObject(field, kBodyFields); !object) {
        return tl::unexpected(object.error());
    }
    auto characterClass = ReadMember(
        field, "class", [&](const Field& member) { return ReadNamed(member, names.classes, "class"); });
    if (!characterClass) {
        return tl::unexpected(characterClass.error());
    }
    auto parts = ReadMember(field, "parts", ReadBodyParts);
    if (!parts) {
        return tl::unexpected(parts.error());
    }
    auto textures = ReadMember(field, "textures", ReadTextureFolder);
    if (!textures) {
        return tl::unexpected(textures.error());
    }
    auto states = ReadMember(field, "states",
                             [&](const Field& member) { return ReadStates(member, kBodyStates, names); });
    if (!states) {
        return tl::unexpected(states.error());
    }
    return MonsterBody{.characterClass = *characterClass,
                       .parts = std::move(*parts),
                       .textures = std::move(*textures),
                       .states = *states};
}

// What a monster draws: the monster model it names, or a body, never both.
[[nodiscard]] Result<std::variant<MonsterModelIndex, MonsterBody>> ReadFigure(const Field& field,
                                                                              const Names& names) {
    const auto model = OptionalMember(field, "model");
    const auto body = OptionalMember(field, "body");
    if (model && body) {
        return Refuse(field.path, "has both a model and a body");
    }
    if (model) {
        auto place = ReadNamed(*model, names.monsterModels, "monster model");
        if (!place) {
            return tl::unexpected(place.error());
        }
        return MonsterModelIndex{.index = *place};
    }
    if (body) {
        auto read = ReadBody(*body, names);
        if (!read) {
            return tl::unexpected(read.error());
        }
        return std::move(*read);
    }
    return Refuse(field.path, "has neither a model nor a body");
}

// The glow of a monster model: the mesh, never the hidden one, with its strength.
[[nodiscard]] Result<void> ReadGlow(const Field& field, Monster& monster) {
    const auto mesh = OptionalMember(field, "glowMesh");
    if (!mesh) {
        if (const auto strength = OptionalMember(field, "glowStrength")) {
            return Refuse(strength->path, "is there without a glowMesh");
        }
        return {};
    }
    auto glowMesh = ReadTwoByteNumber(*mesh);
    if (!glowMesh) {
        return tl::unexpected(glowMesh.error());
    }
    if (monster.hiddenMesh == *glowMesh) {
        return Refuse(mesh->path, "is the same mesh as the hiddenMesh");
    }
    auto strength = ReadMember(field, "glowStrength", ReadGlowStrength);
    if (!strength) {
        return tl::unexpected(strength.error());
    }
    monster.glow = MonsterGlow{.mesh = *glowMesh, .strength = *strength};
    return {};
}

// The hidden mesh and the glow, which only a monster with a monster model has.
[[nodiscard]] Result<void> ReadMeshes(const Field& field, Monster& monster) {
    if (std::holds_alternative<MonsterBody>(monster.figure)) {
        for (const std::string_view name : kMeshFields) {
            if (const auto member = OptionalMember(field, name)) {
                return Refuse(member->path, "is for a monster model, and this monster has a body");
            }
        }
        return {};
    }
    if (const auto hidden = OptionalMember(field, "hiddenMesh")) {
        auto mesh = ReadTwoByteNumber(*hidden);
        if (!mesh) {
            return tl::unexpected(mesh.error());
        }
        monster.hiddenMesh = *mesh;
    }
    return ReadGlow(field, monster);
}

// The look levels that have a light of their own, in words, as "0, 1 and 3": those of the table of the
// drawing (Mu/Assets/MeshDrawing.hpp), so the list stays in one place.
[[nodiscard]] std::string LitLookLevelsText() {
    const auto& lights = mu::assets::kLookLevelLights;
    std::string text;
    for (std::size_t index = 0; index < lights.size(); ++index) {
        if (index > 0) {
            text += index + 1 == lights.size() ? " and " : ", ";
        }
        text += std::to_string(lights[index].level);
    }
    return text;
}

// A look level with a known light, in the table of the drawing.
[[nodiscard]] Result<std::uint8_t> ReadLookLevel(const Field& field) {
    auto level = ReadWholeNumber(field, kMostOfOneByte);
    if (!level) {
        return tl::unexpected(level.error());
    }
    const auto lookLevel = static_cast<std::uint8_t>(*level);
    if (!mu::assets::LightOfLookLevel(lookLevel)) {
        return Refuse(field.path,
                      "has no known light: only the look levels " + LitLookLevelsText() + " have one");
    }
    return lookLevel;
}

// The map where a monster appears on the server, and its level there.
[[nodiscard]] Result<void> ReadPlace(const Field& field, Monster& monster) {
    auto map = ReadMember(field, "map", ReadFilledText);
    if (!map) {
        return tl::unexpected(map.error());
    }
    auto level = ReadMember(field, "level", ReadTwoByteNumber);
    if (!level) {
        return tl::unexpected(level.error());
    }
    monster.map = std::move(*map);
    monster.level = *level;
    return {};
}

[[nodiscard]] Result<Monster> ReadMonster(const Field& field, const Names& names) {
    if (auto object = CheckObject(field, kMonsterFields); !object) {
        return tl::unexpected(object.error());
    }
    Monster read;
    auto number = ReadMember(field, "number", ReadTwoByteNumber);
    if (!number) {
        return tl::unexpected(number.error());
    }
    auto name = ReadMember(field, "name", ReadFilledText);
    if (!name) {
        return tl::unexpected(name.error());
    }
    if (auto place = ReadPlace(field, read); !place) {
        return tl::unexpected(place.error());
    }
    auto figure = ReadFigure(field, names);
    if (!figure) {
        return tl::unexpected(figure.error());
    }
    read.number = *number;
    read.name = std::move(*name);
    read.figure = std::move(*figure);
    if (auto meshes = ReadMeshes(field, read); !meshes) {
        return tl::unexpected(meshes.error());
    }
    auto lookLevel = ReadMember(field, "lookLevel", ReadLookLevel);
    if (!lookLevel) {
        return tl::unexpected(lookLevel.error());
    }
    auto source = ReadMember(field, "source", ReadFilledText);
    if (!source) {
        return tl::unexpected(source.error());
    }
    read.lookLevel = *lookLevel;
    read.source = std::move(*source);
    return read;
}

[[nodiscard]] Result<std::vector<Monster>> ReadMonsters(const Field& field, const Names& names) {
    PlaceBy<std::uint16_t> numbers;
    return ReadList<Monster>(field, [&](const Field& item, std::size_t index) -> Result<Monster> {
        auto read = ReadMonster(item, names);
        if (!read) {
            return read;
        }
        if (auto once = KeepOnce(numbers, read->number, index, MemberPath(item.path, "number"), field.path,
                                 "number " + std::to_string(read->number));
            !once) {
            return tl::unexpected(once.error());
        }
        return read;
    });
}

[[nodiscard]] Result<void> CheckFormat(const Field& root) {
    auto format = MemberOf(root, "format");
    if (!format) {
        return tl::unexpected(format.error());
    }
    if (auto kind = CheckKind(*format, JsonKind::Number); !kind) {
        return kind;
    }
    if (format->value.AsInteger() != kCharactersDataFormat) {
        return Refuse(format->path, "is not " + std::to_string(kCharactersDataFormat) +
                                        ", the only format that this reader reads");
    }
    return {};
}

// The parts of the text in the order in which they name each other: the actions, the classes, the monster
// models and the monsters.
[[nodiscard]] Result<CharactersData> ReadData(const Field& root) {
    if (auto kind = CheckKind(root, JsonKind::Object); !kind) {
        return tl::unexpected(kind.error());
    }
    if (auto format = CheckFormat(root); !format) {
        return tl::unexpected(format.error());
    }
    if (auto object = CheckObject(root, kRootFields); !object) {
        return tl::unexpected(object.error());
    }
    Names names;
    CharactersData data;
    auto player = ReadMember(root, "player", ReadPlayerModel);
    if (!player) {
        return tl::unexpected(player.error());
    }
    auto actions = ReadMember(root, "playerActions",
                              [&](const Field& field) { return ReadPlayerActions(field, names); });
    if (!actions) {
        return tl::unexpected(actions.error());
    }
    auto classes = ReadMember(root, "classes", [&](const Field& field) { return ReadClasses(field, names); });
    if (!classes) {
        return tl::unexpected(classes.error());
    }
    auto models = ReadMember(root, "monsterModels",
                             [&](const Field& field) { return ReadMonsterModels(field, names); });
    if (!models) {
        return tl::unexpected(models.error());
    }
    auto monsters =
        ReadMember(root, "monsters", [&](const Field& field) { return ReadMonsters(field, names); });
    if (!monsters) {
        return tl::unexpected(monsters.error());
    }
    data.player = std::move(*player);
    data.playerActions = std::move(*actions);
    data.classes = std::move(*classes);
    data.monsterModels = std::move(*models);
    data.monsters = std::move(*monsters);
    return data;
}

} // namespace

Result<CharactersData> ReadCharactersData(std::string_view text) {
    auto document = nexum::core::ReadJson(text);
    if (!document) {
        return tl::unexpected(document.error());
    }
    return ReadData(Field{.value = document->Root(), .path = {}});
}

} // namespace mu::characters
