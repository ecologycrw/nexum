#include "Mu/Recording/StateDigest.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <numeric>
#include <span>
#include <string_view>
#include <type_traits>

#include "Mu/Characters/Appearance.hpp"
#include "Mu/Items/Item.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Nexum/Core/Fnv1a.hpp"

namespace mu::recording {

namespace {

using nexum::core::Fnv1a64;

// A new field in a struct of the view (P-0022). Each struct below is read by a structured binding that names
// all of its fields, in the order of the declaration. With one field more, or one less, the binding does not
// compile, whatever the compiler and the size of the struct. What to do then:
//
// 1. name the field in the binding, in its place, and add it to the hash: a name that is not added compiles;
// 2. raise kDigestVersion (Mu/Recording/Recording.hpp), because the recordings of before have the old digest;
// 3. write the field in the format (Mu/Recording/StateDigest.hpp and docs/modules/mu-recording.md), in the
//    lists of StateDigestTest.cpp and in state_digest_values.py, which computes the two values of that test.
//
// A binding goes by place, and not by name: a field that moves inside its struct has to move in the binding
// too. ObjectName and WorldView are classes, whose fields no binding reads: the review looks for a new one.

void AddFlag(Fnv1a64& hash, bool value) noexcept {
    hash.AddByte(value ? std::byte{1} : std::byte{0});
}

template <typename Enum>
    requires std::is_enum_v<Enum>
void AddEnum(Fnv1a64& hash, Enum value) noexcept {
    hash.AddLittleEndian(static_cast<std::underlying_type_t<Enum>>(value));
}

void AddId(Fnv1a64& hash, const world::ObjectId& id) noexcept {
    // All the fields. If this does not compile, see "A new field", above.
    const auto& [value] = id;
    hash.AddLittleEndian(value);
}

void AddCell(Fnv1a64& hash, const world::Cell& cell) noexcept {
    // All the fields. If this does not compile, see "A new field", above.
    const auto& [x, y] = cell;
    hash.AddLittleEndian(x);
    hash.AddLittleEndian(y);
}

void AddStats(Fnv1a64& hash, const world::HeroStats& stats) noexcept {
    // All the fields. If this does not compile, see "A new field", above.
    const auto& [health, shield, mana, ability, attackSpeed, magicSpeed] = stats;
    hash.AddLittleEndian(health);
    hash.AddLittleEndian(shield);
    hash.AddLittleEndian(mana);
    hash.AddLittleEndian(ability);
    hash.AddLittleEndian(attackSpeed);
    hash.AddLittleEndian(magicSpeed);
}

void AddMaxima(Fnv1a64& hash, const world::HeroMaxima& maxima) noexcept {
    // All the fields. If this does not compile, see "A new field", above.
    const auto& [health, shield, mana, ability] = maxima;
    hash.AddLittleEndian(health);
    hash.AddLittleEndian(shield);
    hash.AddLittleEndian(mana);
    hash.AddLittleEndian(ability);
}

void AddHero(Fnv1a64& hash, const world::Hero& hero) noexcept {
    // All the fields. If this does not compile, see "A new field", above.
    const auto& [loaded, id, map, position, stats, maxima] = hero;
    AddFlag(hash, loaded);
    AddId(hash, id);
    hash.AddLittleEndian(map);
    AddCell(hash, position);
    AddStats(hash, stats);
    AddMaxima(hash, maxima);
}

// The size in one byte, because a name keeps at most 10, and then the bytes: without the size, "ab" followed
// by "c" would give the same digest as "abc".
void AddName(Fnv1a64& hash, const world::ObjectName& name) noexcept {
    const std::string_view text = name.View();
    hash.AddLittleEndian(static_cast<std::uint8_t>(text.size()));
    hash.Add(text);
}

void AddWornItem(Fnv1a64& hash, const characters::WornItem& item) noexcept {
    // All the fields. If this does not compile, see "A new field", above.
    const auto& [present, group, number, glow, excellent, ancient] = item;
    AddFlag(hash, present);
    hash.AddLittleEndian(group);
    hash.AddLittleEndian(number);
    hash.AddLittleEndian(glow);
    AddFlag(hash, excellent);
    AddFlag(hash, ancient);
}

void AddAppearance(Fnv1a64& hash, const characters::Appearance& appearance) noexcept {
    // All the fields. If this does not compile, see "A new field", above.
    const auto& [characterClass, pose, fullAncientSet, gameMaster, worn, wings, pet, fenrir] = appearance;
    hash.AddLittleEndian(characterClass);
    hash.AddLittleEndian(pose);
    AddFlag(hash, fullAncientSet);
    AddFlag(hash, gameMaster);
    for (const characters::WornItem& item : worn) {
        AddWornItem(hash, item);
    }
    AddWornItem(hash, wings);
    AddWornItem(hash, pet);
    AddEnum(hash, fenrir);
}

[[nodiscard]] std::uint64_t ObjectDigest(const world::WorldObject& object) noexcept {
    // All the fields. If this does not compile, see "A new field", above.
    const auto& [id, kind, position, target, rotation, name, appearance, effectCount, typeNumber] = object;
    Fnv1a64 hash;
    AddId(hash, id);
    AddEnum(hash, kind);
    AddCell(hash, position);
    AddCell(hash, target);
    hash.AddLittleEndian(rotation);
    AddName(hash, name);
    AddAppearance(hash, appearance);
    hash.AddLittleEndian(effectCount);
    hash.AddLittleEndian(typeNumber);
    return hash.Value();
}

void AddItem(Fnv1a64& hash, const items::Item& item) noexcept {
    // All the fields. If this does not compile, see "A new field", above.
    const auto& [group, number, level, durability, hasOption, optionType, optionLevel, luck, skill, excellent,
                 hasAncient, ancientSet, ancientBonusLevel, hasHarmony, harmonyNumber, harmonyLevel,
                 option380, hasSockets, socketBonus, socketCount, sockets] = item;
    hash.AddLittleEndian(group);
    hash.AddLittleEndian(number);
    hash.AddLittleEndian(level);
    hash.AddLittleEndian(durability);
    AddFlag(hash, hasOption);
    hash.AddLittleEndian(optionType);
    hash.AddLittleEndian(optionLevel);
    AddFlag(hash, luck);
    AddFlag(hash, skill);
    hash.AddLittleEndian(excellent);
    AddFlag(hash, hasAncient);
    hash.AddLittleEndian(ancientSet);
    hash.AddLittleEndian(ancientBonusLevel);
    AddFlag(hash, hasHarmony);
    hash.AddLittleEndian(harmonyNumber);
    hash.AddLittleEndian(harmonyLevel);
    AddFlag(hash, option380);
    AddFlag(hash, hasSockets);
    hash.AddLittleEndian(socketBonus);
    hash.AddLittleEndian(socketCount);
    for (const std::uint8_t socket : sockets) {
        hash.AddLittleEndian(socket);
    }
}

[[nodiscard]] std::uint64_t EntryDigest(const world::InventoryEntry& entry) noexcept {
    // All the fields. If this does not compile, see "A new field", above.
    const auto& [slot, item] = entry;
    Fnv1a64 hash;
    hash.AddLittleEndian(slot);
    AddItem(hash, item);
    return hash.Value();
}

// The sum of the digests, modulo 2^64: adding does not care about the order.
template <typename Value>
[[nodiscard]] std::uint64_t SumOfDigests(std::span<const Value> values,
                                         std::uint64_t (*digest)(const Value&) noexcept) noexcept {
    return std::transform_reduce(values.begin(), values.end(), std::uint64_t{0}, std::plus<>{}, digest);
}

// The view keeps at most one object for each id of 2 bytes and one entry for each slot of 1 byte, so both
// counts fit in 4 bytes.
[[nodiscard]] std::uint32_t CountOf(std::size_t size) noexcept {
    return static_cast<std::uint32_t>(size);
}

} // namespace

std::uint64_t StateDigestOf(const world::WorldView& view) noexcept {
    Fnv1a64 hash;
    AddHero(hash, view.HeroState());
    hash.AddLittleEndian(SumOfDigests(view.Objects(), ObjectDigest));
    hash.AddLittleEndian(SumOfDigests(view.Inventory(), EntryDigest));
    hash.AddLittleEndian(CountOf(view.Objects().size()));
    hash.AddLittleEndian(CountOf(view.Inventory().size()));
    hash.AddLittleEndian(view.TerrainChanges());
    hash.AddLittleEndian(view.IgnoredEvents());
    return hash.Value();
}

} // namespace mu::recording
