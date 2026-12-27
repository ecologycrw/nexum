"""Computes the two fixed values of StateDigestTest.cpp, apart from the client (P-0022).

Usage: py Games/MuOnline/Tests/state_digest_values.py  (use python3 on Linux and macOS)

It follows only the description of the format, in docs/modules/mu-recording.md ("A impressão do estado, versão 1"): it
reads no file, and it shares no code with the client. So a value that both give is the one of the format, and not only
the one that the client gives today. When the digest gains a version, change the tables and the scene here, from the
new description, run the script and copy the values to the test. Never copy to here a value that the client gave.

scripts/checks/tests/test_state_digest_values.py checks that the values of the test are the ones of this script.
"""

from __future__ import annotations

from collections.abc import Mapping

# Each part of the format: its numbers in their order, with the size of each one in bytes. The view is the hero and
# the numbers of its end; the sums are of the digests of the objects and of the entries, modulo 2^64.
VIEW_END = {
    "sum of the objects": 8, "sum of the entries": 8, "objects": 4, "entries": 4,
    "terrain changes": 8, "ignored events": 8,
}
HERO = {
    "loaded": 1, "id": 2, "map": 2, "x": 1, "y": 1,
    "health": 4, "shield": 4, "mana": 4, "ability": 4, "attack speed": 2, "magic speed": 2,
    "most health": 4, "most shield": 4, "most mana": 4, "most ability": 4,
}
# An object is these numbers, the size of its name in 1 byte and its bytes, its appearance, and the last numbers.
OBJECT = {"id": 2, "kind": 1, "x": 1, "y": 1, "target x": 1, "target y": 1, "rotation": 1}
OBJECT_END = {"effects": 1, "type number": 2}
# An appearance is these numbers, the 7 worn items, the wings, the pet, and the variant of the Fenrir in 1 byte.
APPEARANCE = {"class": 1, "pose": 1, "full ancient set": 1, "game master": 1}
WORN_PLACES = ("left hand", "right hand", "helm", "armor", "pants", "gloves", "boots", "wings", "pet")
WORN_ITEM = {"present": 1, "group": 1, "number": 2, "glow": 1, "excellent": 1, "ancient": 1}
# An entry of the inventory is the slot and the item, with its 15 sockets.
ENTRY = {
    "slot": 1, "group": 1, "number": 2, "level": 1, "durability": 1,
    "has option": 1, "option type": 1, "option level": 1, "luck": 1, "skill": 1, "excellent": 1,
    "has ancient": 1, "ancient set": 1, "ancient bonus level": 1,
    "has harmony": 1, "harmony number": 1, "harmony level": 1, "option 380": 1,
    "has sockets": 1, "socket bonus": 1, "socket count": 1, **{f"socket {index}": 1 for index in range(15)},
}


def fnv1a(data: bytes) -> int:
    """The 64-bit FNV-1a: each byte enters with an exclusive or, followed by a multiplication by the prime."""
    value = 0xCBF29CE484222325
    for byte in data:
        value = (value ^ byte) * 0x100000001B3 % 2**64
    return value


def pack(layout: Mapping[str, int], values: Mapping[str, int]) -> bytes:
    """The numbers of a part, each in little-endian with its size. A number that is not given is zero."""
    unknown = values.keys() - layout.keys()
    if unknown:
        raise ValueError(f"the format has no {', '.join(sorted(unknown))}")
    return b"".join(values.get(name, 0).to_bytes(size, "little") for name, size in layout.items())


def object_digest(numbers: Mapping[str, int], name: str = "", appearance: Mapping[str, int] | None = None,
                  worn: Mapping[str, Mapping[str, int]] | None = None, fenrir: int = 0,
                  end: Mapping[str, int] | None = None) -> int:
    text = name.encode("utf-8")
    items = b"".join(pack(WORN_ITEM, (worn or {}).get(place, {})) for place in WORN_PLACES)
    return fnv1a(pack(OBJECT, numbers) + bytes([len(text)]) + text + pack(APPEARANCE, appearance or {}) + items
                 + bytes([fenrir]) + pack(OBJECT_END, end or {}))


def entry_digest(numbers: Mapping[str, int]) -> int:
    return fnv1a(pack(ENTRY, numbers))


def view_digest(hero: Mapping[str, int], objects: list[int], entries: list[int], terrain_changes: int,
                ignored_events: int) -> int:
    """The digest of the view, from the digests of its objects and of its entries."""
    return fnv1a(pack(HERO, hero) + pack(VIEW_END, {
        "sum of the objects": sum(objects) % 2**64, "sum of the entries": sum(entries) % 2**64,
        "objects": len(objects), "entries": len(entries),
        "terrain changes": terrain_changes, "ignored events": ignored_events,
    }))


def scene_digest() -> int:
    """The scene of the test: the hero, a player that walks, a monster that stands, a sword and an item with sockets,
    one change of the terrain and one ignored event."""
    hero = {
        "loaded": 1, "id": 0x0200, "map": 0, "x": 145, "y": 123,
        "health": 110, "shield": 5, "mana": 20, "ability": 7, "attack speed": 29, "magic speed": 30,
        "most health": 120, "most shield": 6, "most mana": 30, "most ability": 8,
    }
    player = object_digest(
        {"id": 0x0201, "kind": 0, "x": 146, "y": 124, "target x": 147, "target y": 125, "rotation": 2},
        name="test1Dk",
        appearance={"class": 4, "pose": 2},
        worn={
            "armor": {"present": 1, "group": 8, "number": 1, "glow": 2, "excellent": 1},
            "wings": {"present": 1, "group": 12, "number": 3},
        },
        fenrir=2,  # blue
        end={"effects": 1},
    )
    monster = object_digest(
        {"id": 0x0021, "kind": 1, "x": 135, "y": 124, "target x": 135, "target y": 124, "rotation": 3},
        end={"type number": 14},
    )
    no_socket_bonus = 0x0F
    sword = entry_digest({
        "slot": 12, "group": 0, "number": 1, "level": 3, "durability": 22, "has option": 1, "option level": 1,
        "luck": 1, "skill": 1, "excellent": 0x05, "socket bonus": no_socket_bonus,
    })
    empty_socket = 0xFE
    socketed = entry_digest({
        "slot": 0, "group": 0, "number": 26, "durability": 80, "has sockets": 1, "socket bonus": no_socket_bonus,
        "socket count": 3, "socket 0": empty_socket, "socket 1": 0x11, "socket 2": empty_socket,
    })
    return view_digest(hero, [player, monster], [sword, socketed], terrain_changes=1, ignored_events=1)


def values() -> dict[str, int]:
    """The two values, by their names in StateDigestTest.cpp."""
    return {"kEmptyDigest": view_digest({}, [], [], terrain_changes=0, ignored_events=0), "kSceneDigest": scene_digest()}


if __name__ == "__main__":
    for constant, digest in values().items():
        print(f"{constant} = 0x{digest:016X}")
