"""Keeps the layers apart and each external library behind its module (INV-02 and INV-10).

Four kinds of rules:
- layers: Engine never depends on Kit, and Engine/Core depends on no other engine module;
- games and tools (ADR 0043): no layer and no game depends on a tool, and each game stands alone. The tools of a
  game (Games/<Game>/Tools/<Tool>) may use the layers, their own game and Tools/, but no other game and no tool of
  another game. Tools/ may use the layers and the games, but never the tools of a game. The games and the tools are
  found by their folders, their headers by the folders inside Public/ (and the folder of each tool), and their
  targets by the CMake files, without a list written by hand. tests/architecture/OtherGame stands for another game;
- owners: SDL, the operating system and the other libraries are used only where their owners are (ADR 0033). Public
  headers never expose them, but for the math header of the core, whose GLM types are the vocabulary of the engine,
  and the single header of Engine/Authoring, through which the panels of each game use ImGui (ADR 0049). The
  internals of ImGui (imgui_internal.h and its stb files) stay in the Private folder of Engine/Authoring;
- areas: inside the kit and inside each game, an area only uses the ones its line of areas.txt declares (ADR 0053),
  and tests/architecture/OtherGame uses every area of the kit (P-0084). These rules live in module_areas.py.

Every C++ file and every CMake file of Engine, Kit, Games and tests is checked. In Tools/, only the rule of the tools
of the games: the tools of Tools/ may use anything else. The rest of tests/ may use the games and the tools.
"""

from __future__ import annotations

import re
from collections.abc import Iterator
from dataclasses import dataclass
from pathlib import Path

from . import module_areas
from .findings import Finding
from .repository import IGNORED_FOLDERS, is_game_tool, iter_files, read_text, relative

NAME = "architecture"

_INCLUDE = re.compile(r'^\s*#\s*include\s*[<"](?P<header>[^>"]+)[>"]', re.MULTILINE)
_BLOCK_COMMENT = re.compile(r"/\*.*?\*/", re.DOTALL)
_LINE_COMMENT = re.compile(r"//[^\n]*")
_CMAKE_COMMENT = re.compile(r"#[^\n]*")
_CMAKE_FILES = ("CMakeLists.txt", ".cmake")

# Letter case is ignored: on Windows, an include written with the wrong case still finds the file.
_HEADER_GROUPS = {
    "kit": re.compile(r"^nexum/gridrpg/", re.IGNORECASE),
    "engine-module": re.compile(r"^nexum/(?!core/|gridrpg/)[a-z0-9]+/", re.IGNORECASE),
    "sdl": re.compile(r"^SDL3?(_\w+)?(/|\.h$)|^SDL_", re.IGNORECASE),
    "os": re.compile(
        r"^(windows\.h|winsock2?\.h|ws2tcpip\.h|winuser\.h|d3d\d*\.h|dxgi\d*\.h|io\.h|direct\.h|process\.h"
        r"|unistd\.h|pthread\.h|dlfcn\.h|fcntl\.h|poll\.h|netdb\.h|sys/.*|arpa/.*|netinet/.*|linux/.*|mach/.*"
        r"|CoreFoundation/.*|Metal/.*)$",
        re.IGNORECASE,
    ),
    "asio": re.compile(r"^asio(\.hpp$|/)", re.IGNORECASE),
    "entt": re.compile(r"^entt/", re.IGNORECASE),
    "rmlui": re.compile(r"^rmlui/", re.IGNORECASE),
    # imconfig.h is included by imgui.h; imgui_internal.h and the stb files are the internals, a group of their own.
    "imgui": re.compile(r"^(imgui(\.h$|_(?!internal\.h$)|/)|imconfig\.h$)", re.IGNORECASE),
    "imgui-internal": re.compile(r"^(imgui_internal|imstb_\w+)\.h$", re.IGNORECASE),
    "tracy": re.compile(r"^tracy/", re.IGNORECASE),
    "miniaudio": re.compile(r"^miniaudio\.h$", re.IGNORECASE),
    "glm": re.compile(r"^glm/", re.IGNORECASE),
    "yyjson": re.compile(r"^yyjson(\.h$|/)", re.IGNORECASE),
    "libjpeg-turbo": re.compile(r"^(jpeglib|jerror|jconfig|jmorecfg|turbojpeg)\.h$", re.IGNORECASE),
    "cgltf": re.compile(r"^cgltf(_write)?\.h$", re.IGNORECASE),
}

_TARGET_GROUPS = {
    "kit": re.compile(r"\b(nexum_gridrpg\w*|Nexum::GridRpg)\b"),
    "sdl": re.compile(r"\bSDL3(_\w+)?::"),
    "asio": re.compile(r"\basio::"),
    "entt": re.compile(r"\bEnTT::"),
    "rmlui": re.compile(r"\bRmlUi::"),
    "imgui": re.compile(r"\bimgui::"),
    "tracy": re.compile(r"\bTracy::"),
    "glm": re.compile(r"\bglm::"),
    # Any word that starts with yyjson: the target yyjson::yyjson, but also find_package(yyjson) and the variables of
    # the package, because only the core may even look for it (ADR 0050). my_yyjson or nexum_core_json are other words.
    "yyjson": re.compile(r"\byyjson", re.IGNORECASE),
    "libjpeg-turbo": re.compile(r"\b(JPEG::|libjpeg-turbo::)"),
    # cgltf has no target: its folder is found with find_path and named CGLTF_INCLUDE_DIRS.
    "cgltf": re.compile(r"\bcgltf", re.IGNORECASE),
}

_IMPORTER = "Games/MuOnline/Tools/MuImport"
_AUTHORING = "Engine/Authoring"

# Each library and the places where it may appear: the Private folder and the CMakeLists.txt of its module.
_OWNERS = {
    "sdl": ("Engine/Platform/Private/", "Engine/Platform/CMakeLists.txt",
            "Engine/Render/Private/", "Engine/Render/CMakeLists.txt"),
    "os": ("Engine/Platform/Private/",),
    "asio": ("Engine/Net/Private/", "Engine/Net/CMakeLists.txt"),
    "entt": ("Engine/World/Private/", "Engine/World/CMakeLists.txt"),
    "rmlui": ("Engine/Ui/Private/", "Engine/Ui/CMakeLists.txt"),
    "imgui": (f"{_AUTHORING}/Private/", f"{_AUTHORING}/Public/Nexum/Authoring/Gui.hpp",
              f"{_AUTHORING}/CMakeLists.txt"),
    "imgui-internal": (f"{_AUTHORING}/Private/",),
    "tracy": ("Engine/Debug/Private/", "Engine/Debug/CMakeLists.txt"),
    "miniaudio": ("Engine/Audio/Private/", "Engine/Audio/CMakeLists.txt"),
    "glm": ("Engine/Core/Private/", "Engine/Core/Public/Nexum/Core/Math.hpp", "Engine/Core/CMakeLists.txt"),
    # Behind the neutral reader Nexum/Core/Json.hpp, which does not show it (ADR 0050).
    "yyjson": ("Engine/Core/Private/", "Engine/Core/CMakeLists.txt"),
    "libjpeg-turbo": (f"{_IMPORTER}/Private/Formats/Texture/", f"{_IMPORTER}/CMakeLists.txt"),
    "cgltf": (f"{_IMPORTER}/Tests/",),
}

_LAYER_REASONS = {
    "kit": "must not depend on the kit: the dependencies only go down (INV-02)",
    "engine-module": "must not depend on other engine modules: Engine/Core is the base of everything (INV-02)",
}

# What each layer cannot depend on, besides the games and the tools. The first match wins.
_LAYERS: tuple[tuple[str, frozenset[str]], ...] = (
    ("Engine/Core/", frozenset({"kit", "engine-module"})),
    ("Engine/", frozenset({"kit"})),
    ("Kit/", frozenset()),
)

_GAMES_FOLDER = "Games"
_TOOLS_FOLDER = "Tools"
# The fixture of another game, built with the engine and the kit alone (INV-02).
_OTHER_GAME = "tests/architecture/OtherGame"
_FIXTURE_GAMES = (_OTHER_GAME,)
_SCANNED_FOLDERS = ("Engine", "Kit", "Games", "Tools", "tests")

# The commands that declare a target, and the name they give it. A name may hold variables, as in
# muonline_${target}: each variable stands for any word.
_DECLARED_TARGET = re.compile(
    r"\b(?:nexum_add_(?:library|program|tests|fuzz_target)|add_(?:library|executable|custom_target))\s*\(\s*"
    r"(?P<name>[A-Za-z0-9_.+\-${}]+)",
    re.IGNORECASE,
)
_VARIABLE = re.compile(r"\$\{[^}]*\}")


@dataclass(frozen=True)
class Part:
    """A game or a tool, which other code includes or links when it depends on it.

    kind is "game", "tool" (in Tools/) or "game-tool" (in Games/<Game>/Tools/). game is the folder of the game of a
    game or of a tool of a game, and empty for a tool of Tools/.
    """

    kind: str
    name: str
    game: str
    headers: tuple[str, ...]
    targets: tuple[str, ...]


def part_reason(part: Part) -> str:
    if part.kind == "game":
        return (f"must not depend on the game {part.name}: the dependencies only go down, and each game stands alone "
                "(INV-02, ADR 0043)")
    if part.kind == "tool":
        return (f"must not depend on the tool {part.name}: no layer and no game depends on a tool, and no tool enters "
                "the player build (INV-02, ADR 0043)")
    return f"must not depend on the tool {part.name}: only the tools of {part.game} may (INV-02, ADR 0043)"


def _subfolders(folder: Path) -> list[Path]:
    if not folder.is_dir():
        return []
    return sorted((entry for entry in folder.iterdir() if entry.is_dir()), key=lambda entry: entry.name)


def _folders_below(folder: Path, skip: Path | None) -> Iterator[Path]:
    """The folder and every folder below it, but for the skipped one and the folders the repository ignores."""
    yield folder
    for entry in _subfolders(folder):
        if entry.name not in IGNORED_FOLDERS and entry != skip:
            yield from _folders_below(entry, skip)


def _header_roots(folder: Path, skip: Path | None, own: tuple[str, ...]) -> tuple[str, ...]:
    """The first folder of the includes of a part: each folder directly inside one of its Public folders."""
    roots = set(own)
    for below in _folders_below(folder, skip):
        if below.name == "Public":
            roots.update(entry.name for entry in _subfolders(below))
    return tuple(sorted(roots))


def _declared_targets(folder: Path, skip: Path | None) -> tuple[str, ...]:
    names: set[str] = set()
    for below in _folders_below(folder, skip):
        for file in sorted(below.iterdir(), key=lambda entry: entry.name):
            if file.is_file() and file.name.endswith(_CMAKE_FILES):
                text = _CMAKE_COMMENT.sub("", read_text(file))
                names.update(match.group("name") for match in _DECLARED_TARGET.finditer(text))
    # A name that is only a variable, or starts with one, would stand for any target.
    return tuple(sorted(name for name in names if re.match(r"[A-Za-z0-9_]", name)))


def discover(root: Path) -> list[Part]:
    """The games of Games/, the fixture of another game, the tools of each game and the tools of Tools/."""
    parts: list[Part] = []
    for game in _subfolders(root / _GAMES_FOLDER):
        where = f"{_GAMES_FOLDER}/{game.name}"
        tools = game / _TOOLS_FOLDER
        parts.append(Part("game", where, where, _header_roots(game, tools, ()), _declared_targets(game, tools)))
        for tool in _subfolders(tools):
            parts.append(Part("game-tool", f"{where}/{_TOOLS_FOLDER}/{tool.name}", where,
                              _header_roots(tool, None, (tool.name,)), _declared_targets(tool, None)))
    for fixture in _FIXTURE_GAMES:
        folder = root / fixture
        if folder.is_dir():
            parts.append(Part("game", fixture, fixture, _header_roots(folder, None, ()), _declared_targets(folder, None)))
    for tool in _subfolders(root / _TOOLS_FOLDER):
        parts.append(Part("tool", f"{_TOOLS_FOLDER}/{tool.name}", "", _header_roots(tool, None, (tool.name,)),
                          _declared_targets(tool, None)))
    return parts


def _header_pattern(part: Part) -> re.Pattern[str] | None:
    if not part.headers:
        return None
    return re.compile(rf"^(?:{'|'.join(re.escape(root) for root in part.headers)})/", re.IGNORECASE)


def _target_pattern(part: Part) -> re.Pattern[str] | None:
    if not part.targets:
        return None
    names = ("".join(r"\w+" if piece.startswith("${") else re.escape(piece) for piece in _split_keep(name))
             for name in part.targets)
    return re.compile(rf"\b(?:{'|'.join(names)})\b")


def _split_keep(text: str) -> list[str]:
    """The literal pieces and the variables of a name, in order."""
    pieces: list[str] = []
    position = 0
    for match in _VARIABLE.finditer(text):
        pieces.append(text[position:match.start()])
        pieces.append(match.group(0))
        position = match.end()
    pieces.append(text[position:])
    return [piece for piece in pieces if piece]


def _owner_of(where: str) -> str:
    """The part a file belongs to: a game, a tool or the fixture; empty for the layers and the rest of tests/."""
    parts = where.split("/")
    if is_game_tool(where):
        return "/".join(parts[:4])
    if parts[0] in (_GAMES_FOLDER, _TOOLS_FOLDER) and len(parts) > 2:
        return "/".join(parts[:2])
    return next((fixture for fixture in _FIXTURE_GAMES if where.startswith(f"{fixture}/")), "")


def forbidden_parts(where: str, parts: list[Part]) -> list[Part]:
    """The games and tools a file cannot depend on (ADR 0043)."""
    if where.startswith(f"{_TOOLS_FOLDER}/"):
        return [part for part in parts if part.kind == "game-tool"]
    if where.startswith(("Engine/", "Kit/")):
        return list(parts)
    owner = _owner_of(where)
    mine = next((part for part in parts if part.name == owner), None)
    if mine is None:
        return []
    if mine.kind == "game-tool":
        # The layers, the own game, its other tools and Tools/ stay allowed.
        return [part for part in parts if part.kind != "tool" and part.game != mine.game]
    # The code of a game: every other game and every tool, its own included.
    return [part for part in parts if part.name != mine.name]


def forbidden_groups(where: str) -> frozenset[str]:
    """The layers above a file and the libraries it does not own. The tools of Tools/ may use any library."""
    if where.startswith(f"{_TOOLS_FOLDER}/"):
        return frozenset()
    forbidden: set[str] = set()
    for prefix, groups in _LAYERS:
        if where.startswith(prefix):
            forbidden |= groups
            break
    for library, owners in _OWNERS.items():
        if not any(where.startswith(owner) for owner in owners):
            forbidden.add(library)
    return frozenset(forbidden)


def _reason(group: str) -> str:
    if group in _LAYER_REASONS:
        return _LAYER_REASONS[group]
    owners = ", ".join(owner for owner in _OWNERS[group] if not owner.endswith(_CMAKE_FILES))
    return f"must not use {group}: only {owners} may (INV-10)"


def _without_comments(text: str) -> str:
    return _LINE_COMMENT.sub("", _BLOCK_COMMENT.sub("", text))


def run(root: Path) -> list[Finding]:
    parts = discover(root)
    findings: list[Finding] = []
    for folder in _SCANNED_FOLDERS:
        for file in iter_files(root / folder, ".cpp", ".hpp", ".h"):
            _check_includes(root, file, parts, findings)
        for file in iter_files(root / folder, *_CMAKE_FILES):
            _check_targets(root, file, parts, findings)
    findings.extend(module_areas.findings(NAME, root))
    findings.extend(module_areas.unused_by_the_other_game(NAME, root, _OTHER_GAME))
    return findings


def _check_includes(root: Path, file: Path, parts: list[Part], findings: list[Finding]) -> None:
    where = relative(root, file)
    groups = sorted(forbidden_groups(where))
    forbidden = [(part, pattern) for part in forbidden_parts(where, parts) if (pattern := _header_pattern(part))]
    for match in _INCLUDE.finditer(_without_comments(read_text(file))):
        header = match.group("header")
        for group in groups:
            if _HEADER_GROUPS[group].search(header):
                findings.append(Finding(NAME, where, f"includes <{header}>: this code {_reason(group)}"))
        for part, pattern in forbidden:
            if pattern.search(header):
                findings.append(Finding(NAME, where, f"includes <{header}>: this code {part_reason(part)}"))


def _check_targets(root: Path, file: Path, parts: list[Part], findings: list[Finding]) -> None:
    where = relative(root, file)
    text = _CMAKE_COMMENT.sub("", read_text(file))
    for group in sorted(forbidden_groups(where) & _TARGET_GROUPS.keys()):
        if _TARGET_GROUPS[group].search(text):
            findings.append(Finding(NAME, where, f"links a forbidden target: this code {_reason(group)}"))
    for part in forbidden_parts(where, parts):
        pattern = _target_pattern(part)
        if pattern and pattern.search(text):
            findings.append(Finding(NAME, where, f"links a forbidden target: this code {part_reason(part)}"))
