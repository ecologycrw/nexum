// Fuzz target of the reader of the data of the characters and of the monsters (cmake/NexumFuzzing.cmake,
// CA-04 of slice 6): any bytes give the data or a refusal, never a crash. A text that is not JSON keeps the
// reason of the JSON reader of the core, word for word; any other refusal starts with the path of a field of
// the text, or "the root", and says why after ": ". The data read keeps each promise of
// Mu/Characters/CharactersData.hpp: each range, each name of the cache, each action, id and number once, and
// each reference found. Written again in a single form of this target, the data has each value of the text,
// so no value was read from the wrong field or lost, and the form is read back as the same data.
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <variant>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/Assets/MeshDrawing.hpp"
#include "Mu/Characters/CharactersData.hpp"
#include "Nexum/Animation/FrameAdvance.hpp"
#include "Nexum/Core/Json.hpp"

namespace {

namespace characters = mu::characters;
using characters::CharactersData;
using characters::MonsterBody;
using characters::MonsterModelIndex;
using characters::SpeedBonus;
using nexum::animation::ClipEnd;
using nexum::core::JsonItems;
using nexum::core::JsonKind;
using nexum::core::JsonMember;
using nexum::core::JsonValue;

// The path of the root in a refusal, and what comes between a path and its reason.
constexpr std::string_view kRoot = "the root";
constexpr std::string_view kBecause = ": ";
// The letters of the name of a field of the format.
constexpr std::string_view kNameLetters = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
// The most steps in the path of a field of the format: classes[0].forms[0].parts.head.
constexpr std::size_t kLongestPath = 6;
// The characters that leave a source, an id or a name empty.
constexpr std::string_view kBlanks = " \t\n\r";
// The names of the states and of the parts in the text, in the order of their enums.
constexpr std::array<std::string_view, characters::kClassStateCount> kClassStates{"idle",  "walk",  "run",
                                                                                  "punch", "shock", "death"};
constexpr std::array<std::string_view, characters::kBodyPartCount> kBodyParts{"head", "armor", "pants",
                                                                              "gloves", "boots"};
constexpr std::array<std::string_view, characters::kBodyStateCount> kBodyStates{
    "idle", "safeIdle", "walk", "run", "attack1", "attack2", "shock", "appear"};
// Room for the digits of any number of 64 bits and of the shortest form of any double.
constexpr std::size_t kDigits = 32;

// A promise of the reader that does not hold ends the run, which libFuzzer and the test of the seeds take as
// a crash.
void Require(bool promise) {
    if (!promise) {
        std::abort();
    }
}

// --- The refusals.

// Whether `rest` is ": " and then a reason.
[[nodiscard]] bool IsReason(std::string_view rest) {
    return rest.starts_with(kBecause) && rest.size() > kBecause.size();
}

// Whether `rest` is the name of the last field of a path and then the reason.
[[nodiscard]] bool EndsPath(std::string_view rest, std::string_view name) {
    return rest.starts_with(name) && IsReason(rest.substr(name.size()));
}

// What a step of a path did: it went into a value, it ended the path with the reason, or it named no field.
enum class Step : std::uint8_t { Deeper, Ended, Wrong };

// The place in a list at the start of `rest`, as in "[2]": goes into that item.
[[nodiscard]] Step StepIntoList(JsonValue& value, std::string_view& rest) {
    const std::size_t close = rest.find(']');
    if (!rest.starts_with('[') || close == std::string_view::npos) {
        return Step::Wrong;
    }
    const std::string_view digits = rest.substr(1, close - 1);
    const char* const end = digits.data() + digits.size();
    std::size_t index = 0;
    const auto read = std::from_chars(digits.data(), end, index);
    const JsonItems items = value.Items();
    if (read.ec != std::errc{} || read.ptr != end || index >= items.size()) {
        return Step::Wrong;
    }
    auto item = items.begin();
    for (std::size_t skipped = 0; skipped < index; ++skipped) {
        ++item;
    }
    value = *item;
    rest.remove_prefix(close + 1);
    return IsReason(rest) ? Step::Ended : Step::Deeper;
}

// The name of a member at the start of `rest`: goes into that member. A name that the format does not know
// ends the path, and it may have any character, so each name of the object is tried first. A name of the
// format has only letters and digits, and when the object does not have it, the field is missing, which also
// ends the path.
[[nodiscard]] Step StepIntoObject(JsonValue& value, std::string_view& rest) {
    for (const JsonMember member : value.Members()) {
        if (EndsPath(rest, member.name)) {
            return Step::Ended;
        }
    }
    const std::size_t length = std::min(rest.find_first_not_of(kNameLetters), rest.size());
    const std::string_view name = rest.substr(0, length);
    if (name.empty()) {
        return Step::Wrong;
    }
    const auto member = value.Member(name);
    if (!member) {
        return EndsPath(rest, name) ? Step::Ended : Step::Wrong;
    }
    value = *member;
    rest.remove_prefix(length);
    return Step::Deeper;
}

// Whether a refusal of a text that is JSON starts with the path of a field of `root` and then the reason: a
// field that is in the text, or that is missing from an object that is.
[[nodiscard]] bool NamesAField(const JsonValue& root, std::string_view reason) {
    if (EndsPath(reason, kRoot)) {
        return true;
    }
    JsonValue value = root;
    std::string_view rest = reason;
    for (std::size_t step = 0; step < kLongestPath; ++step) {
        Step taken = Step::Wrong;
        if (step == 0) {
            taken = value.Kind() == JsonKind::Object ? StepIntoObject(value, rest) : Step::Wrong;
        } else if (value.Kind() == JsonKind::List) {
            taken = StepIntoList(value, rest);
        } else if (value.Kind() == JsonKind::Object && rest.starts_with('.')) {
            rest.remove_prefix(1);
            taken = StepIntoObject(value, rest);
        }
        if (taken != Step::Deeper) {
            return taken == Step::Ended;
        }
    }
    return false;
}

// A refusal says why. When the text is not JSON, the reason is the one of the JSON reader of the core;
// otherwise it starts with the path of a field.
void CheckRefusal(std::string_view text, std::string_view reason) {
    Require(!reason.empty());
    const auto document = nexum::core::ReadJson(text);
    if (!document) {
        Require(reason == document.error().message);
        return;
    }
    Require(NamesAField(document->Root(), reason));
}

// --- The promises of the data.

[[nodiscard]] bool IsFilled(std::string_view text) {
    return text.find_first_not_of(kBlanks) != std::string_view::npos;
}

[[nodiscard]] bool IsSpeed(float speed) {
    return speed >= 0.0F && speed <= static_cast<float>(characters::kFastestActionSpeed);
}

[[nodiscard]] bool IsTiming(const characters::ActionTiming& timing) {
    return IsSpeed(timing.speed) && (timing.end == ClipEnd::Repeat || timing.end == ClipEnd::StopAtEnd);
}

[[nodiscard]] bool IsModelName(std::string_view name) {
    return mu::assets::ModelPathOfName(name, "the fuzz target").has_value();
}

[[nodiscard]] bool IsTextureFolder(std::string_view name) {
    return mu::assets::TextureFolderPathOf(name).has_value();
}

template <typename Key>
[[nodiscard]] bool AllDifferent(std::vector<Key> keys) {
    std::ranges::sort(keys);
    return std::ranges::adjacent_find(keys) == keys.end();
}

// The actions of the player, each once, sorted for the states to look for theirs.
[[nodiscard]] std::vector<std::uint16_t> CheckPlayerActions(const CharactersData& data) {
    std::vector<std::uint16_t> actions;
    for (const characters::PlayerAction& action : data.playerActions) {
        Require(IsTiming(action.timing) && IsFilled(action.source));
        Require(action.bonus == SpeedBonus::None || action.bonus == SpeedBonus::Attack);
        actions.push_back(action.action);
    }
    std::ranges::sort(actions);
    Require(std::ranges::adjacent_find(actions) == actions.end());
    return actions;
}

// Each state has an action of the player.
template <std::size_t Count>
void CheckStates(const std::array<std::uint16_t, Count>& states, const std::vector<std::uint16_t>& actions) {
    Require(std::ranges::all_of(
        states, [&actions](std::uint16_t action) { return std::ranges::binary_search(actions, action); }));
}

void CheckClasses(const CharactersData& data, const std::vector<std::uint16_t>& actions) {
    std::vector<std::string_view> ids;
    for (const characters::CharacterClass& characterClass : data.classes) {
        Require(IsFilled(characterClass.id) && IsFilled(characterClass.source));
        CheckStates(characterClass.states, actions);
        Require(IsSpeed(characterClass.walkSpeed) && IsSpeed(characterClass.runSpeed));
        Require(!characterClass.forms.empty() && characterClass.forms.size() <= characters::kMostClassForms);
        for (const characters::ClassForm& form : characterClass.forms) {
            Require(IsFilled(form.name) && std::ranges::all_of(form.parts, IsModelName));
        }
        ids.emplace_back(characterClass.id);
    }
    Require(AllDifferent(std::move(ids)));
}

void CheckMonsterModels(const CharactersData& data) {
    std::vector<std::string_view> ids;
    for (const characters::MonsterModel& model : data.monsterModels) {
        Require(IsFilled(model.id) && IsFilled(model.source));
        Require(IsModelName(model.look.model) && IsTextureFolder(model.look.textures));
        Require(std::ranges::all_of(model.actions, IsTiming));
        ids.emplace_back(model.id);
    }
    Require(AllDifferent(std::move(ids)));
}

// What a monster draws: the monster model it names, with its meshes, or a body, without them.
void CheckFigure(const CharactersData& data, const characters::Monster& monster,
                 const std::vector<std::uint16_t>& actions) {
    if (const auto* model = std::get_if<MonsterModelIndex>(&monster.figure)) {
        Require(model->index < data.monsterModels.size());
        if (monster.glow) {
            Require(monster.glow->strength >= 0.0F && monster.glow->strength <= 1.0F);
            Require(monster.hiddenMesh != monster.glow->mesh);
        }
        return;
    }
    const auto* body = std::get_if<MonsterBody>(&monster.figure);
    Require(body != nullptr && !monster.hiddenMesh.has_value() && !monster.glow.has_value());
    Require(body->characterClass < data.classes.size());
    Require(!body->parts.empty() && std::ranges::all_of(body->parts, IsModelName));
    Require(IsTextureFolder(body->textures));
    CheckStates(body->states, actions);
}

void CheckMonsters(const CharactersData& data, const std::vector<std::uint16_t>& actions) {
    std::vector<std::uint16_t> numbers;
    for (const characters::Monster& monster : data.monsters) {
        Require(IsFilled(monster.name) && IsFilled(monster.map) && IsFilled(monster.source));
        // A look level with a light in the table of the drawing, as CharactersData.hpp promises.
        Require(mu::assets::LightOfLookLevel(monster.lookLevel).has_value());
        CheckFigure(data, monster, actions);
        numbers.push_back(monster.number);
    }
    Require(AllDifferent(std::move(numbers)));
}

void CheckData(const CharactersData& data) {
    Require(IsModelName(data.player.model) && IsTextureFolder(data.player.textures));
    const std::vector<std::uint16_t> actions = CheckPlayerActions(data);
    CheckClasses(data, actions);
    CheckMonsterModels(data);
    CheckMonsters(data, actions);
}

// --- The single form.

// Writes a text of the format in a single form: no spaces, the fields in the order of CharactersData.hpp, a
// whole number with its digits, a number that the data keeps in a float as the shortest form that reads back
// as the same double, and texts with only the escapes JSON asks for.
class FormWriter {
public:
    void Open(char bracket) {
        Separate();
        m_form += bracket;
        m_written.push_back(false);
    }

    void Close(char bracket) {
        m_form += bracket;
        m_written.pop_back();
    }

    // The name of a member, whose value comes next.
    void Name(std::string_view name) {
        Separate();
        WriteText(name);
        m_form += ':';
        m_afterName = true;
    }

    void Text(std::string_view text) {
        Separate();
        WriteText(text);
    }

    void Boolean(bool value) {
        Separate();
        m_form += value ? "true" : "false";
    }

    void Whole(std::uint64_t number) {
        Separate();
        std::array<char, kDigits> digits{};
        const auto written = std::to_chars(digits.data(), digits.data() + digits.size(), number);
        Require(written.ec == std::errc{});
        m_form.append(digits.data(), written.ptr);
    }

    // With a point when the shortest form has neither a point nor an exponent, so the number is read back as
    // one that is not written as a whole number, and a -0 keeps its sign.
    void FloatNumber(float number) {
        Separate();
        std::array<char, kDigits> digits{};
        const auto written =
            std::to_chars(digits.data(), digits.data() + digits.size(), static_cast<double>(number));
        Require(written.ec == std::errc{});
        const std::string_view shortest(digits.data(), written.ptr);
        m_form += shortest;
        if (shortest.find_first_of(".e") == std::string_view::npos) {
            m_form += ".0";
        }
    }

    [[nodiscard]] std::string Take() { return std::move(m_form); }

private:
    // The comma before a value that is not the first of its list or object, unless the value is the one of a
    // name.
    void Separate() {
        if (m_afterName) {
            m_afterName = false;
            return;
        }
        if (!m_written.empty()) {
            if (m_written.back()) {
                m_form += ',';
            }
            m_written.back() = true;
        }
    }

    // Only the escapes JSON asks for, the quote, the backslash and the control characters, and every other
    // character as its own bytes of UTF-8.
    void WriteText(std::string_view text) {
        constexpr std::string_view kHexDigits = "0123456789abcdef";
        constexpr unsigned char kFirstNotControl = 0x20U;
        m_form += '"';
        for (const char letter : text) {
            const auto byte = static_cast<unsigned char>(letter);
            if (letter == '"' || letter == '\\') {
                m_form += '\\';
                m_form += letter;
            } else if (byte < kFirstNotControl) {
                m_form += "\\u00";
                m_form += kHexDigits[static_cast<std::size_t>(byte) >> 4U];
                m_form += kHexDigits[static_cast<std::size_t>(byte) & 0x0FU];
            } else {
                m_form += letter;
            }
        }
        m_form += '"';
    }

    std::string m_form;
    // For each open list or object, whether a value was written in it.
    std::vector<bool> m_written;
    bool m_afterName = false;
};

[[nodiscard]] std::string_view EndName(ClipEnd end) {
    return end == ClipEnd::StopAtEnd ? "stop" : "repeat";
}

void WriteTiming(FormWriter& writer, const characters::ActionTiming& timing) {
    writer.Name("speed");
    writer.FloatNumber(timing.speed);
    writer.Name("end");
    writer.Text(EndName(timing.end));
}

template <std::size_t Count>
void WriteStates(FormWriter& writer, const std::array<std::uint16_t, Count>& actions,
                 const std::array<std::string_view, Count>& names) {
    writer.Open('{');
    for (std::size_t state = 0; state < Count; ++state) {
        writer.Name(names[state]);
        writer.Whole(actions[state]);
    }
    writer.Close('}');
}

void WriteModelInFolder(FormWriter& writer, const characters::ModelInFolder& look) {
    writer.Name("model");
    writer.Text(look.model);
    writer.Name("textures");
    writer.Text(look.textures);
}

void WritePlayerAction(FormWriter& writer, const characters::PlayerAction& action) {
    writer.Open('{');
    writer.Name("action");
    writer.Whole(action.action);
    WriteTiming(writer, action.timing);
    writer.Name("bonus");
    writer.Text(action.bonus == SpeedBonus::Attack ? "attack" : "none");
    writer.Name("source");
    writer.Text(action.source);
    writer.Close('}');
}

void WriteForm(FormWriter& writer, const characters::ClassForm& form) {
    writer.Open('{');
    writer.Name("name");
    writer.Text(form.name);
    writer.Name("parts");
    writer.Open('{');
    for (std::size_t part = 0; part < kBodyParts.size(); ++part) {
        writer.Name(kBodyParts[part]);
        writer.Text(form.parts[part]);
    }
    writer.Close('}');
    writer.Close('}');
}

void WriteClass(FormWriter& writer, const characters::CharacterClass& characterClass) {
    writer.Open('{');
    writer.Name("id");
    writer.Text(characterClass.id);
    writer.Name("states");
    WriteStates(writer, characterClass.states, kClassStates);
    writer.Name("walkSpeed");
    writer.FloatNumber(characterClass.walkSpeed);
    writer.Name("runSpeed");
    writer.FloatNumber(characterClass.runSpeed);
    writer.Name("hairPulse");
    writer.Boolean(characterClass.hairPulse);
    writer.Name("forms");
    writer.Open('[');
    for (const characters::ClassForm& form : characterClass.forms) {
        WriteForm(writer, form);
    }
    writer.Close(']');
    writer.Name("source");
    writer.Text(characterClass.source);
    writer.Close('}');
}

void WriteMonsterModel(FormWriter& writer, const characters::MonsterModel& model) {
    writer.Open('{');
    writer.Name("id");
    writer.Text(model.id);
    WriteModelInFolder(writer, model.look);
    writer.Name("actions");
    writer.Open('[');
    for (const characters::ActionTiming& action : model.actions) {
        writer.Open('{');
        WriteTiming(writer, action);
        writer.Close('}');
    }
    writer.Close(']');
    writer.Name("source");
    writer.Text(model.source);
    writer.Close('}');
}

// The body of a monster, with the id of its class.
void WriteBody(FormWriter& writer, const CharactersData& data, const MonsterBody& body) {
    writer.Open('{');
    writer.Name("class");
    writer.Text(data.classes[body.characterClass].id);
    writer.Name("parts");
    writer.Open('[');
    for (const std::string& part : body.parts) {
        writer.Text(part);
    }
    writer.Close(']');
    writer.Name("textures");
    writer.Text(body.textures);
    writer.Name("states");
    WriteStates(writer, body.states, kBodyStates);
    writer.Close('}');
}

// A monster, with the id of its monster model or with its body.
void WriteMonster(FormWriter& writer, const CharactersData& data, const characters::Monster& monster) {
    writer.Open('{');
    writer.Name("number");
    writer.Whole(monster.number);
    writer.Name("name");
    writer.Text(monster.name);
    writer.Name("map");
    writer.Text(monster.map);
    writer.Name("level");
    writer.Whole(monster.level);
    if (const auto* model = std::get_if<MonsterModelIndex>(&monster.figure)) {
        writer.Name("model");
        writer.Text(data.monsterModels[model->index].id);
    } else if (const auto* body = std::get_if<MonsterBody>(&monster.figure)) {
        writer.Name("body");
        WriteBody(writer, data, *body);
    }
    if (monster.hiddenMesh) {
        writer.Name("hiddenMesh");
        writer.Whole(*monster.hiddenMesh);
    }
    if (monster.glow) {
        writer.Name("glowMesh");
        writer.Whole(monster.glow->mesh);
        writer.Name("glowStrength");
        writer.FloatNumber(monster.glow->strength);
    }
    writer.Name("lookLevel");
    writer.Whole(monster.lookLevel);
    writer.Name("source");
    writer.Text(monster.source);
    writer.Close('}');
}

// The data in the single form. CheckData came first, so each place that a monster names is in its list.
[[nodiscard]] std::string WriteData(const CharactersData& data) {
    FormWriter writer;
    writer.Open('{');
    writer.Name("format");
    writer.Whole(static_cast<std::uint64_t>(characters::kCharactersDataFormat));
    writer.Name("player");
    writer.Open('{');
    WriteModelInFolder(writer, data.player);
    writer.Close('}');
    writer.Name("playerActions");
    writer.Open('[');
    for (const characters::PlayerAction& action : data.playerActions) {
        WritePlayerAction(writer, action);
    }
    writer.Close(']');
    writer.Name("classes");
    writer.Open('[');
    for (const characters::CharacterClass& characterClass : data.classes) {
        WriteClass(writer, characterClass);
    }
    writer.Close(']');
    writer.Name("monsterModels");
    writer.Open('[');
    for (const characters::MonsterModel& model : data.monsterModels) {
        WriteMonsterModel(writer, model);
    }
    writer.Close(']');
    writer.Name("monsters");
    writer.Open('[');
    for (const characters::Monster& monster : data.monsters) {
        WriteMonster(writer, data, monster);
    }
    writer.Close(']');
    writer.Close('}');
    return writer.Take();
}

// --- Each value of the text.

// Two numbers are the same when they are kept as the same float, as the reader keeps a speed. A whole number
// of the format, up to 65535, is kept exactly. A number beyond the floats is compared as it is.
[[nodiscard]] bool SameNumber(double text, double form) {
    constexpr auto kLargestFloat = static_cast<double>(std::numeric_limits<float>::max());
    if (std::abs(text) > kLargestFloat || std::abs(form) > kLargestFloat) {
        return text == form;
    }
    return static_cast<float>(text) == static_cast<float>(form);
}

[[nodiscard]] bool SameValue(const JsonValue& text, const JsonValue& form);

[[nodiscard]] bool SameItems(const JsonValue& text, const JsonValue& form) {
    const JsonItems textItems = text.Items();
    const JsonItems formItems = form.Items();
    if (textItems.size() != formItems.size()) {
        return false;
    }
    auto formItem = formItems.begin();
    for (const JsonValue item : textItems) {
        if (!SameValue(item, *formItem)) {
            return false;
        }
        ++formItem;
    }
    return true;
}

// The names of an object are each once (the JSON reader of the core), so the same count and each member of
// the text found in the form make the same members.
[[nodiscard]] bool SameMembers(const JsonValue& text, const JsonValue& form) {
    if (text.Members().size() != form.Members().size()) {
        return false;
    }
    for (const JsonMember member : text.Members()) {
        const auto found = form.Member(member.name);
        if (!found || !SameValue(member.value, *found)) {
            return false;
        }
    }
    return true;
}

// Whether the form has the value of the text: the same kind; the same number as a float, the same text or the
// same true or false; the items of a list in the same order; and the members of an object by their names, in
// any order. A list or an object is only compared when both are one, and the form nests them at most 6 levels
// deep, so the comparison may call itself.
[[nodiscard]] bool SameValue(const JsonValue& text, const JsonValue& form) {
    if (text.Kind() != form.Kind()) {
        return false;
    }
    switch (text.Kind()) {
    case JsonKind::Number:
        return SameNumber(text.AsNumber().value_or(0.0), form.AsNumber().value_or(0.0));
    case JsonKind::List:
        return SameItems(text, form);
    case JsonKind::Object:
        return SameMembers(text, form);
    case JsonKind::Null:
    case JsonKind::Boolean:
    case JsonKind::Text:
        break;
    }
    return text.AsText() == form.AsText() && text.AsBoolean() == form.AsBoolean();
}

// The data that the reader took has each value of the text, and its single form is read back as the same
// data.
void CheckAgainstText(std::string_view text, const CharactersData& data) {
    const std::string form = WriteData(data);
    // A speed of the text may be shorter than its single form, and a form over the limit of the JSON reader
    // is refused before the library.
    if (form.size() > nexum::core::kJsonMaxBytes) {
        return;
    }
    const auto textDocument = nexum::core::ReadJson(text);
    const auto formDocument = nexum::core::ReadJson(form);
    Require(textDocument.has_value() && formDocument.has_value());
    Require(SameValue(textDocument->Root(), formDocument->Root()));
    const auto again = characters::ReadCharactersData(form);
    Require(again.has_value());
    Require(WriteData(*again) == form);
}

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const std::span<const std::uint8_t> bytes(data, size);
    std::string text(bytes.size(), '\0');
    std::ranges::transform(bytes, text.begin(), [](std::uint8_t byte) { return static_cast<char>(byte); });

    const auto read = characters::ReadCharactersData(text);
    if (!read) {
        CheckRefusal(text, read.error().message);
        return 0;
    }
    CheckData(*read);
    CheckAgainstText(text, *read);
    return 0;
}
