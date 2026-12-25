"""Refuses a test that fails when a real time passes a limit, unless its program runs alone (P-0061).

The test programs run at the same time on a developer's computer (P-0060), and a busy computer can make such a test
fail with nothing wrong. Its program needs RUN_SERIAL TRUE in the CMakeLists.txt of its folder.

Only a time that comes from the real clock counts: an Elapsed() or a Lap() of a nexum::time::MonotonicClock, straight
or through the variables of the same block. A test with times it made up, a least time, a time compared with another
real time and the patience of a loop never fail for a busy computer, and are not refused.

It does not see: a real time that comes from a function, a header or a member of another object; a limit kept in a
bool before the assertion; the number of frames or tries that fit in a time; and two programs that share a file or a
port. This is no compiler: it reads the code as clang-format writes it, with a space around each comparison.
"""

from __future__ import annotations

import re
from collections.abc import Iterator
from pathlib import Path

from . import cmake_language
from .cpp_rules_check import strip_comments_and_strings
from .findings import Finding
from .repository import iter_files, read_text, relative

NAME = "timed-tests"

_FOLDERS = ("Engine", "Kit", "Games", "Tools", "tests")
_TEST_COMMANDS = frozenset({"nexum_add_tests", "target_sources"})
_TRUE = frozenset({"TRUE", "ON", "YES", "1"})

_CLOCK = re.compile(r"\bMonotonicClock\s+(\w+)\s*(?:\{\s*\})?\s*$")
_DECLARATION = re.compile(
    r"^(?:\w+\s*\([^()]*\)\s*)?(?!return\b|else\b|using\b|delete\b|goto\b)[\w:]+(?:<.*?>)?(?:\s+[\w:]+(?:<.*?>)?)*"
    r"[\s&*]+(\w+)\s*(?:=(?!=)|\{|\(|$)")
_ASSIGNMENT = re.compile(r"^(\w+)\s*[+]?=(?!=)")
_READING = re.compile(r"\b(\w+)\s*\.\s*(?:Elapsed|Lap)\s*\(\s*\)")
_WORD = re.compile(r"(?<![.\w:])(?<!->)[A-Za-z_]\w*")
_COMPARISON = re.compile(r"\s(<=|>=|<|>|==|!=)\s")
_ASSERTION = re.compile(r"\b(?:CHECK|REQUIRE)(?P<kind>_FALSE|_LT|_LE|_GT|_GE)?(?:_MESSAGE)?\s*\(")
_OPPOSITE = {"<": ">=", "<=": ">", ">": "<=", ">=": "<"}
_BY_NAME = {"_LT": "<", "_LE": "<=", "_GT": ">", "_GE": ">="}
_BLOCK_BEFORE = re.compile(r"(?:[)\];{}]|\b(?:else|do|try|const|mutable|noexcept|override))\s*$|->\s*[\w:<>&*\s]+$|^\s*$")
_SCOPE = re.compile(r"^\s*(?:inline\s+)?(?:namespace|struct|class|union|extern)\b")

_CLOCK_KIND, _TIME_KIND, _OTHER_KIND = "clock", "time", "other"


class _Names:
    """What each name stands for, block by block: a real clock, a time read from one, or anything else."""

    def __init__(self) -> None:
        self._blocks: list[dict[str, str]] = [{}]

    def open(self) -> None:
        self._blocks.append({})

    def close(self) -> None:
        if len(self._blocks) > 1:
            self._blocks.pop()

    def declare(self, name: str, kind: str) -> None:
        self._blocks[-1][name] = kind

    def assign(self, name: str, kind: str) -> None:
        for block in reversed(self._blocks):
            if name in block:
                block[name] = kind
                return

    def kind(self, name: str) -> str:
        return next((block[name] for block in reversed(self._blocks) if name in block), _OTHER_KIND)

    def is_time(self, expression: str) -> bool:
        """Whether the expression is a real time. A comparison gives a bool, which is no time."""
        if _COMPARISON.search(expression):
            return False
        return (any(self.kind(match.group(1)) == _CLOCK_KIND for match in _READING.finditer(expression))
                or any(self.kind(word) == _TIME_KIND for word in _WORD.findall(expression)))


def _statements(code: str) -> Iterator[tuple[str, int, str]]:
    """Each statement, with where it starts and what ends it: ';', '{' for a block that opens or '}' for one that
    closes. The braces of a value, as in Seconds{0.5}, stay inside the statement."""
    start = 0
    values = 0  # the open braces of values
    parentheses: list[int] = [0]
    for at, character in enumerate(code):
        if character == "(":
            parentheses[-1] += 1
        elif character == ")":
            parentheses[-1] -= 1
        elif character == "{":
            before = code[start:at]
            if values == 0 and (_BLOCK_BEFORE.search(before) or _SCOPE.match(before)):
                yield before, start, "{"
                start = at + 1
                parentheses.append(0)
            else:
                values += 1
        elif character == "}":
            if values > 0:
                values -= 1
            else:
                yield code[start:at], start, "}"
                start = at + 1
                if len(parentheses) > 1:
                    parentheses.pop()
        elif character == ";" and values == 0 and parentheses[-1] <= 0:
            yield code[start:at], start, ";"
            start = at + 1


def _arguments(text: str, opening: int) -> list[str]:
    """The arguments of the call whose '(' is at 'opening'."""
    depth = 0
    parts, start = [], opening + 1
    for at in range(opening, len(text)):
        if text[at] in "([{":
            depth += 1
        elif text[at] in ")]}":
            depth -= 1
            if depth == 0:
                return [*parts, text[start:at]]
        elif text[at] == "," and depth == 1:
            parts.append(text[start:at])
            start = at + 1
    return [*parts, text[start:]]


def _is_limit(names: _Names, left: str, operator: str, right: str) -> bool:
    """Whether the comparison only holds while a real time stays below something that is not one."""
    if operator in ("<", "<="):
        return names.is_time(left) and not names.is_time(right)
    return operator in (">", ">=") and names.is_time(right) and not names.is_time(left)


def _has_limit(names: _Names, kind: str | None, arguments: list[str]) -> bool:
    if kind in _BY_NAME:
        return len(arguments) > 1 and _is_limit(names, arguments[0], _BY_NAME[kind], arguments[1])
    for part in re.split(r"&&|\|\|", arguments[0]):
        found = _COMPARISON.search(part)
        if found is None:
            continue
        operator = found.group(1)
        if kind == "_FALSE":
            operator = _OPPOSITE.get(operator, operator)
        if _is_limit(names, part[:found.start()], operator, part[found.end():]):
            return True
    return False


def time_limits(text: str) -> list[int]:
    """The line of each assertion of the file that fails when a real time passes a limit."""
    code = strip_comments_and_strings(text)
    names = _Names()
    lines: list[int] = []
    for statement, start, end in _statements(code):
        for assertion in _ASSERTION.finditer(statement):
            if _has_limit(names, assertion.group("kind"), _arguments(statement, assertion.end() - 1)):
                lines.append(code.count("\n", 0, start + assertion.start()) + 1)
        words = re.sub(r"^\s*#[^\n]*$", "", statement, flags=re.MULTILINE).strip()
        clock, declared, assigned = _CLOCK.search(words), _DECLARATION.match(words), _ASSIGNMENT.match(words)
        if end == ";" and clock:
            names.declare(clock.group(1), _CLOCK_KIND)
        elif end == ";" and (declared or assigned):
            found = declared or assigned
            kind = _TIME_KIND if names.is_time(words[found.end(1):]) else _OTHER_KIND
            if declared:
                names.declare(found.group(1), kind)
            elif kind == _TIME_KIND:
                names.assign(found.group(1), kind)
        if end == "{":
            names.open()
        elif end == "}":
            names.close()
    return lines


def _programs(text: str) -> tuple[dict[str, set[str]], set[str]]:
    """The tests of CTest that run each source of the folder, and the tests that run alone."""
    sources: dict[str, set[str]] = {}
    alone: set[str] = set()
    second_runs: set[str] = set()
    for command in cmake_language.commands(text):
        words = [argument.text for argument in command.arguments]
        if command.name in _TEST_COMMANDS and words:
            for word in words[1:]:
                if word.endswith(".cpp"):
                    sources.setdefault(word, set()).add(words[0])
        elif command.name == "nexum_add_direct3d12_run" and words:
            second_runs.add(words[0])
        elif command.name == "set_tests_properties" and "PROPERTIES" in words:
            at = words.index("PROPERTIES")
            properties = dict(zip(words[at + 1::2], words[at + 2::2]))
            if properties.get("RUN_SERIAL", "").upper() in _TRUE:
                alone.update(words[:at])
    for programs in sources.values():
        programs.update({f"{program}_direct3d12" for program in programs & second_runs})
    return sources, alone


def run(root: Path) -> list[Finding]:
    findings: list[Finding] = []
    for folder in _FOLDERS:
        for cmake_file in iter_files(root / folder, "CMakeLists.txt"):
            sources, alone = _programs(read_text(cmake_file))
            for source, programs in sources.items():
                file = cmake_file.parent / source
                together = sorted(programs - alone)
                if not together or not file.is_file():
                    continue
                findings += [
                    Finding(NAME, relative(root, file), f"line {line}: this test fails when a real time passes a "
                            f"limit, and {', '.join(together)} runs together with other programs: give it RUN_SERIAL "
                            f"TRUE with set_tests_properties( in {relative(root, cmake_file)} (P-0061)")
                    for line in time_limits(read_text(file))
                ]
    return findings
