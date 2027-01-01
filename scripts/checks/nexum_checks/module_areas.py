"""Watches which area of a module uses which (P-0037, ADR 0053), as a part of the architecture check.

The kit and each game are one target each (ADR 0022), so the build cannot keep their areas apart. An area is a folder
inside the public headers (Public/Mu/World) or inside Private (Private/World). The file areas.txt, in the folder of the
module, has a line for each area with the areas it uses: "World: Characters, Items, Session". An area that uses no other
has nothing after the colon, and a '#' starts a comment.

The modules are found by their folders, in Kit/ and in Games/, so a new one needs no change here. Only Public and
Private are read: the tests, the program of a game (App) and its tools may use every area. A generated header, which is
not in the repository, belongs to the area of its path, such as Mu/Protocol/Packets.

Every area of the kit is also used by the other game of the tests (P-0084). An area that only MU uses may have the
numbers of MU inside, and nothing would show it (INV-03).
"""

from __future__ import annotations

import posixpath
import re
from collections.abc import Iterator
from dataclasses import dataclass
from pathlib import Path

from .findings import Finding
from .repository import iter_files, read_text, relative
from .structure_check import include_root

AREAS_FILE = "areas.txt"
_KIT_FOLDER = "Kit"
_MODULE_FOLDERS = (_KIT_FOLDER, "Games")
_CPP_FILES = (".cpp", ".hpp", ".h")
_DECISION = "(ADR 0053)"

_NAME = r"[A-Z][A-Za-z0-9]*"
_LINE = re.compile(rf"(?P<area>{_NAME})\s*:\s*(?P<uses>{_NAME}(?:\s*,\s*{_NAME})*)?")
_INCLUDE = re.compile(r'^[ \t]*#[ \t]*include[ \t]*[<"](?P<header>[^>"\n]+)[>"]', re.MULTILINE)
# A text between quotes is matched too, so a "/*" inside it starts no comment: the raw ones, R"(...)", and the others.
_COMMENT_OR_TEXT = re.compile(
    r'(?P<comment>//[^\n]*|/\*.*?\*/)'
    r'|(?<![A-Za-z0-9_])(?:u8|[uUL])?R"(?P<mark>[^()\\\s]{0,16})\(.*?\)(?P=mark)"'
    r'|"(?:\\.|[^"\\\n])*"',
    re.DOTALL,
)


@dataclass(frozen=True)
class Area:
    name: str
    uses: tuple[str, ...]
    line: int
    """The line of the area in areas.txt."""


@dataclass(frozen=True)
class Module:
    where: str
    """The folder of the module, from the root: Games/MuOnline."""
    area_roots: tuple[str, ...]
    """The two folders whose subfolders are the areas, from the folder of the module: Public/Mu and Private."""

    @property
    def list_file(self) -> str:
        return f"{self.where}/{AREAS_FILE}"

    def area_of(self, path: str) -> str:
        """The area of a path from the folder of the module, or an empty text for one outside every area.

        Letter case is ignored in the folders above the area: on Windows, a wrong case still finds the file.
        """
        for area_root in self.area_roots:
            if path.lower().startswith(f"{area_root}/".lower()):
                area, _, rest = path[len(area_root) + 1:].partition("/")
                return area if rest else ""
        return ""


def find_modules(root: Path, parents: tuple[str, ...] = _MODULE_FOLDERS) -> Iterator[Module]:
    for parent in parents:
        folder = root / parent
        if folder.is_dir():
            for entry in sorted(folder.iterdir(), key=lambda item: item.name):
                if entry.is_dir():
                    headers = "/".join(("Public", *include_root(parent, entry.name)))
                    yield Module(f"{parent}/{entry.name}", (headers, "Private"))


def findings(check: str, root: Path) -> list[Finding]:
    """The refusals of every module, in the name of the check that asks for them."""
    return [Finding(check, where, f"{message} {_DECISION}")
            for module in find_modules(root) for where, message in _check_module(root, module)]


def unused_by_the_other_game(check: str, root: Path, game: str) -> list[Finding]:
    """The refusal of each area of the kit without a public header that the other game of the tests includes (P-0084).

    The areas are the folders with files, which the list has to match, so one that nobody declared is seen too. An
    include says that the game uses the area, and not what it does with it: a test in which the numbers of MU would
    give another result, and each new piece of an area that is already used, stay with the author and the reviewer.
    """
    found: list[Finding] = []
    for module in find_modules(root, (_KIT_FOLDER,)):
        known = Module(module.where, module.area_roots[:1])  # Only the public headers: a game knows no other.
        used = {area.lower() for file in iter_files(root / game, *_CPP_FILES)
                for _, _, area in _included_areas(root, known, relative(root, file), read_text(file))}
        for area, folder in _area_folders(root, module).items():
            if area.lower() not in used:
                found.append(Finding(check, f"{module.where}/{folder}",
                                     f"the other game ({game}) does not use the area {area} of the kit: include a public "
                                     "header of the area there, and test it with the numbers of that game, in a case "
                                     "where the ones of MU would give another result (INV-03, P-0084)"))
    return found


def _check_module(root: Path, module: Module) -> Iterator[tuple[str, str]]:
    """The file and the message of each refusal."""
    folders = _area_folders(root, module)
    file = root / module.list_file
    if not file.is_file():
        if len(folders) > 1:
            yield module.list_file, (f"this file is missing: the module has the areas {', '.join(sorted(folders))}, and "
                                     "each one needs a line with the areas it uses")
        return
    text = read_text(file)
    areas: dict[str, Area] = {}
    for message in _read_list(text, areas):
        yield module.list_file, message
    for message in _compare_with_folders(module, folders, areas, max(1, len(text.splitlines()))):
        yield module.list_file, message
    for message in _circles(areas):
        yield module.list_file, message
    yield from _check_includes(root, module, areas, set(folders) | set(areas))


def _area_folders(root: Path, module: Module) -> dict[str, str]:
    """Each area with files in the module, and the first of its folders. An empty folder is no area: Git drops it."""
    folders: dict[str, str] = {}
    for area_root in module.area_roots:
        folder = root / module.where / area_root
        if folder.is_dir():
            for entry in sorted(folder.iterdir(), key=lambda item: item.name):
                if entry.is_dir() and any(iter_files(entry)):
                    folders.setdefault(entry.name, f"{area_root}/{entry.name}")
    return folders


def _read_list(text: str, areas: dict[str, Area]) -> Iterator[str]:
    """Fills the areas with the lines of the file, and gives a message for each line it cannot use."""
    for number, line in enumerate(text.splitlines(), start=1):
        content = line.partition("#")[0].strip()
        if not content:
            continue
        match = _LINE.fullmatch(content)
        if match is None:
            yield f"line {number}: write 'Area: OtherArea, OtherArea', or 'Area:' when it uses no other (in '{content}')"
        elif match["area"] in areas:
            yield f"line {number}: the area {match['area']} is already on line {areas[match['area']].line}"
        else:
            uses = tuple(name.strip() for name in match["uses"].split(",")) if match["uses"] else ()
            areas[match["area"]] = Area(match["area"], uses, number)


def _compare_with_folders(module: Module, folders: dict[str, str], areas: dict[str, Area],
                          last_line: int) -> Iterator[str]:
    for name in sorted(folders.keys() - areas.keys()):
        yield (f"line {last_line}: the list ends without the area {name}, which has files in {folders[name]}: "
               "add a line for it")
    for area in areas.values():
        if area.name not in folders:
            yield (f"line {area.line}: the area {area.name} does not exist: no file in "
                   f"{' or '.join(f'{area_root}/{area.name}' for area_root in module.area_roots)}")
        for used in area.uses:
            if used not in areas:
                yield f"line {area.line}: the area {area.name} uses the area {used}, which has no line in this list"


def _circles(areas: dict[str, Area]) -> Iterator[str]:
    """One message for each group of areas that use each other in a circle, at the line of the first one."""
    reported: set[str] = set()
    for area in areas.values():
        if area.name not in reported and (circle := _way_back(area.name, areas)):
            reported.update(circle)
            yield f"line {area.line}: the areas use each other in a circle: {' -> '.join(circle)}"


def _way_back(start: str, areas: dict[str, Area]) -> list[str]:
    """The shortest way from an area back to itself through the areas it uses, or nothing."""
    seen: set[str] = set()
    ways = [[start]]
    while ways:
        way = ways.pop(0)
        for used in areas[way[-1]].uses:
            if used == start:
                return [*way, start]
            if used in areas and used not in seen:
                seen.add(used)
                ways.append([*way, used])
    return []


def _check_includes(root: Path, module: Module, areas: dict[str, Area],
                    names: set[str]) -> Iterator[tuple[str, str]]:
    spelling = {name.lower(): name for name in names}
    for top in ("Public", "Private"):
        for file in iter_files(root / module.where / top, *_CPP_FILES):
            where = relative(root, file)
            area = module.area_of(where[len(module.where) + 1:])
            if area and area not in areas:
                continue  # The missing line was already refused; until it exists, nobody knows what the area may use.
            for line, header, included in _included_areas(root, module, where, read_text(file)):
                used = spelling.get(included.lower(), included)
                if used == area:
                    continue
                if not area:
                    yield where, (f"line {line}: includes <{header}>: a file outside the areas must not use the area "
                                  f"{used}")
                elif used not in areas[area].uses:
                    yield where, (f"line {line}: includes <{header}>: the area {area} does not declare the area {used} "
                                  f"in {module.list_file}, line {areas[area].line}")


def _included_areas(root: Path, module: Module, where: str, text: str) -> Iterator[tuple[int, str, str]]:
    """The line, the header and the area of each include of a file that reaches an area of the module."""
    code = _COMMENT_OR_TEXT.sub(_blank_what_includes_nothing, text)
    for match in _INCLUDE.finditer(code):
        header = match["header"]
        path = header.replace("\\", "/")
        # As the compiler does: first beside the file, and then in Public, the only folder in the include path.
        beside = posixpath.normpath(posixpath.join(posixpath.dirname(where), path))
        reached = beside if (root / beside).is_file() else posixpath.normpath(f"{module.where}/Public/{path}")
        if reached.lower().startswith(f"{module.where}/".lower()):
            area = module.area_of(reached[len(module.where) + 1:])
            if area:
                yield text.count("\n", 0, match.start("header")) + 1, header, area


def _blank_what_includes_nothing(match: re.Match[str]) -> str:
    """Spaces in the place of a comment or of a text of several lines, whose line breaks stay to keep the numbers.

    A text of one line stays as it is: the header of an include is one, and no line starts inside the others.
    """
    if match["comment"] is None and "\n" not in match.group(0):
        return match.group(0)
    return re.sub(r"[^\n]", " ", match.group(0))
