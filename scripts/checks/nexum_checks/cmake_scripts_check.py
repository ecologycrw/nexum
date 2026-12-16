"""Refuses a CMake script run with -P that does not start with the cmake_minimum_required of the top-level
CMakeLists.txt (P-0040).

A script run with -P is outside the project, so it states the version of CMake itself. Without it, CMake 3 reads the
script with its oldest rules, in which if() does not know IN_LIST and a quoted variable in if() can be read twice,
while CMake 4 no longer has those rules: such a script passed on Windows and failed on the Linux CI (slice 4, T07).

Every CMakeLists.txt and .cmake file of the repository is read for the argument that follows each -P. In it,
${CMAKE_CURRENT_SOURCE_DIR} and ${CMAKE_CURRENT_LIST_DIR} are the folder of the file that has it, ${CMAKE_SOURCE_DIR}
and ${PROJECT_SOURCE_DIR} the root, and any other variable each value a CMake file of the repository gives it, with
set() or with -D. A -P that cannot be followed to a file of the repository is refused too, so that no script escapes
the check. Only the CMake files are read: no other file of the repository runs a script with -P.
"""

from __future__ import annotations

import os
import re
from dataclasses import dataclass
from pathlib import Path

from . import cmake_language
from .findings import Finding
from .repository import iter_files, read_text, relative

NAME = "cmake-scripts"
TOP_LEVEL = "CMakeLists.txt"

_VERSION_COMMAND = "cmake_minimum_required"
_VARIABLE = re.compile(r"\$\{(?P<name>\w+)\}")
_DEFINITION = re.compile(r"^-D(?P<name>\w+)(?::\w+)?=(?P<value>.*)$", re.DOTALL)
_FOLDER_VARIABLES = frozenset({"CMAKE_CURRENT_SOURCE_DIR", "CMAKE_CURRENT_LIST_DIR"})
_ROOT_VARIABLES = frozenset({"CMAKE_SOURCE_DIR", "PROJECT_SOURCE_DIR"})
_NOT_FOLLOWED = (
    "the script run with -P cannot be followed from '{argument}': name it by its path from "
    "${{CMAKE_CURRENT_SOURCE_DIR}} or ${{CMAKE_CURRENT_LIST_DIR}}, or by a variable that a CMake file of the "
    "repository sets to such a path"
)


@dataclass(frozen=True)
class _Value:
    text: str
    folder: Path
    """The folder of the file that has the value."""


@dataclass(frozen=True)
class _ScriptRun:
    """A -P: the file and the line where it is, and the argument that names the script."""

    caller: str
    line: int
    argument: _Value


def run(root: Path) -> list[Finding]:
    root = root.resolve()
    if not (root / TOP_LEVEL).is_file():
        return []  # The structure check reports the missing file.
    required = _version_of(read_text(root / TOP_LEVEL))
    if required is None:
        return [Finding(NAME, TOP_LEVEL, f"the file must start with {_VERSION_COMMAND}(VERSION ...), which every "
                                         "script run with -P repeats")]
    script_runs, definitions = _read_cmake_files(root)
    findings: list[Finding] = []
    scripts: dict[Path, _ScriptRun] = {}
    for script_run in script_runs:
        where = f"line {script_run.line}"
        paths = _expand(script_run.argument, root, definitions, frozenset())
        if paths is None or not all(Path(path).is_absolute() for path in paths):
            message = _NOT_FOLLOWED.format(argument=script_run.argument.text)
            findings.append(Finding(NAME, script_run.caller, f"{where}: {message}"))
            continue
        files = [file for file in (Path(os.path.normpath(path)).resolve() for path in paths)
                 if file.is_relative_to(root) and file.is_file()]
        if not files:
            findings.append(Finding(NAME, script_run.caller, f"{where}: the script run with -P is not a file of the "
                                                             f"repository: '{script_run.argument.text}'"))
        for file in files:
            scripts.setdefault(file, script_run)
    for script, script_run in scripts.items():
        if _version_of(read_text(script)) != required:
            findings.append(Finding(
                NAME, relative(root, script),
                f"the script is run with -P ({script_run.caller}: line {script_run.line}), so its first command must "
                f"be {_VERSION_COMMAND}({required}), as in the top-level CMakeLists.txt: without it, CMake 3 reads the "
                "script with its oldest rules (P-0040)",
            ))
    return findings


def _version_of(text: str) -> str | None:
    """The arguments of the cmake_minimum_required that opens the file, or None when another command opens it."""
    first = next(cmake_language.commands(text), None)
    if first is None or first.name != _VERSION_COMMAND:
        return None
    return " ".join(argument.text for argument in first.arguments)


def _read_cmake_files(root: Path) -> tuple[list[_ScriptRun], dict[str, list[_Value]]]:
    """Each -P of the CMake files, and every value each variable is given with set() or with -D."""
    script_runs: list[_ScriptRun] = []
    definitions: dict[str, list[_Value]] = {}
    for file in iter_files(root):
        if file.name != TOP_LEVEL and not file.name.endswith(".cmake"):
            continue
        caller = relative(root, file)
        for command in cmake_language.commands(read_text(file)):
            arguments = command.arguments
            if command.name == "set" and len(arguments) > 1:
                definitions.setdefault(arguments[0].text, []).append(_Value(arguments[1].text, file.parent))
            for index, argument in enumerate(arguments):
                following = arguments[index + 1].text if index + 1 < len(arguments) else None
                if argument.text == "-P" and following is not None:
                    script_runs.append(_ScriptRun(caller, argument.line, _Value(following, file.parent)))
                definition = _DEFINITION.match(argument.text)
                if definition is None and argument.text == "-D" and following is not None:
                    definition = _DEFINITION.match(f"-D{following}")
                if definition is not None:
                    value = definition.group("value").replace('"', "")
                    definitions.setdefault(definition.group("name"), []).append(_Value(value, file.parent))
    return script_runs, definitions


def _expand(value: _Value, root: Path, definitions: dict[str, list[_Value]], seen: frozenset[str]) -> list[str] | None:
    """Every text the value can be once its variables are replaced, or None when one of them cannot be followed.

    Another '$', as in $ENV{...}, $CACHE{...}, a generator expression or a variable inside the name of another, cannot
    be followed either, and neither can a variable that leads back to itself.
    """
    texts = [""]
    position = 0
    for match in _VARIABLE.finditer(value.text):
        literal = value.text[position:match.start()]
        replacements = _values_of(match.group("name"), value.folder, root, definitions, seen)
        if "$" in literal or replacements is None:
            return None
        texts = [text + literal + replacement for text in texts for replacement in replacements]
        position = match.end()
    rest = value.text[position:]
    return None if "$" in rest else [text + rest for text in texts]


def _values_of(
    name: str, folder: Path, root: Path, definitions: dict[str, list[_Value]], seen: frozenset[str]
) -> list[str] | None:
    if name in _FOLDER_VARIABLES:
        return [folder.as_posix()]
    if name in _ROOT_VARIABLES:
        return [root.as_posix()]
    if name in seen or name not in definitions:
        return None
    values: list[str] = []
    for definition in definitions[name]:
        expanded = _expand(definition, root, definitions, seen | {name})
        if expanded is None:
            return None
        values += expanded
    return values
