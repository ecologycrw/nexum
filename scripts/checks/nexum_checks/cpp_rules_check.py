"""Refuses dangerous C++ that the compiler accepts (INV-05, INV-07, INV-11, INV-12 and INV-14, docs/CONVENTIONS.md).

Each rule lists the only folders where the construct is allowed. An empty list means it is forbidden everywhere.
The rules that free the tools hold in both of their folders: Tools/ and Games/<Game>/Tools/ (ADR 0043).
Every NOLINT, NOLINTNEXTLINE and NOLINTBEGIN must name each check it turns off and have the reason in a comment
on the line above, so that no exception to the static analysis comes in silently (P-0015).
Outside the tests, a function with the same name and the same body in three files or more of a module is refused: the
third copy becomes one function that the others call (P-0057).
"""

from __future__ import annotations

import re
from collections import defaultdict
from dataclasses import dataclass
from pathlib import Path

from . import cmake_language, cpp_functions
from .findings import Finding
from .repository import is_game_tool, iter_files, read_text, relative

NAME = "cpp-rules"

_SCANNED_FOLDERS = ("Engine", "Kit", "Games", "Tools", "tests")
_EXEMPT_FOLDER = "tests/architecture/sanitizer_canary/"
# Counting allocations (INV-13) requires replacing the global allocation functions. Every other rule still applies.
_ALLOCATION_COUNTER_FOLDER = "tests/architecture/frame_allocations/"
# Stands for both folders of the tools in a list of allowed folders: Tools/ and Games/<Game>/Tools/.
_TOOLS = "Tools/"


@dataclass(frozen=True)
class Rule:
    pattern: re.Pattern[str]
    message: str
    allowed_in: tuple[str, ...] = ()

    def allows(self, where: str) -> bool:
        return any(where.startswith(place) or (place == _TOOLS and is_game_tool(where)) for place in self.allowed_in)


_MEMORY_RULES = (
    Rule(re.compile(r"\bnew\b"), "'new' is forbidden: use std::make_unique or a container (INV-11)"),
    Rule(re.compile(r"\b(malloc|calloc|realloc|free)\s*\("), "manual memory management is forbidden (INV-11)"),
)

_OTHER_RULES = (
    Rule(
        re.compile(r"\b(strcpy|strncpy|strcat|strncat|sprintf|vsprintf|gets|scanf|sscanf|fscanf)\s*\("),
        "C string functions without bounds are forbidden: use std::string or std::span",
    ),
    Rule(re.compile(r"\b(rand|srand)\s*\("), "the system rand() is forbidden: use the engine's generator (INV-07)"),
    Rule(
        re.compile(r"\brandom_device\b"),
        "random numbers must come from the engine's generator (INV-07)",
        ("Engine/Platform/Private/",),
    ),
    Rule(
        re.compile(r"\b(system_clock|steady_clock|high_resolution_clock)\b"),
        "time must come from the engine's clocks (INV-05)",
        ("Engine/Time/Private/", _TOOLS),
    ),
    Rule(
        re.compile(r"\breinterpret_cast\b"),
        "never reinterpret bytes: read external data with a bounds-checked reader (INV-12)",
        ("Engine/Platform/Private/",),
    ),
    Rule(
        re.compile(r"\bthrow\b"),
        "exceptions never leave a runtime module: return a Result (INV-14)",
        (_TOOLS, "tests/"),
    ),
)

_DELETE = re.compile(r"\bdelete\b")
# The standard header <new> brings std::launder and the cache line sizes; including it allocates nothing.
_INCLUDE_NEW = re.compile(r"^[ \t]*#[ \t]*include[ \t]*<new>", re.MULTILINE)
_CODE_PARTS = re.compile(
    r"""
    (?P<raw>R"(?P<delimiter>[^()\s]{0,16})\(.*?\)(?P=delimiter)")
    | (?P<block>/\*.*?\*/)
    | (?P<line>//[^\n]*)
    | (?P<string>"(?:\\.|[^"\\\n])*")
    | (?P<char>'(?:\\.|[^'\\\n])+')
    """,
    re.DOTALL | re.VERBOSE,
)


# clang-tidy reads these words anywhere in the line, even inside a string, so they are searched in the whole text.
# NOLINTEND only closes a block, and the reason stays with its NOLINTBEGIN.
_NOLINT = re.compile(r"\bNOLINT(?:NEXTLINE|BEGIN)?\b(?:\((?P<checks>[^)\n]*)\))?")
_COMMENT_START = re.compile(r"^(?://|/\*|\*(?:\s|/|$))")
_COMMENT_MARKERS = re.compile(r"^(?:/+|/\*+|\*+)|\*+/$")


def strip_comments_and_strings(text: str) -> str:
    """Blanks comments and string contents, keeping the line numbers."""

    def blank(match: re.Match[str]) -> str:
        return "".join("\n" if character == "\n" else " " for character in match.group(0))

    return _CODE_PARTS.sub(blank, text)


def _line_of(text: str, position: int) -> int:
    return text.count("\n", 0, position) + 1


def _is_real_delete(code: str, position: int) -> bool:
    """"= delete" removes a function and is allowed."""
    return not code[:position].rstrip().endswith("=")


def _rules_for(where: str) -> tuple[Rule, ...]:
    rules = _OTHER_RULES if where.startswith(_ALLOCATION_COUNTER_FOLDER) else _MEMORY_RULES + _OTHER_RULES
    return tuple(rule for rule in rules if not rule.allows(where))


def _without_include_new(code: str) -> str:
    return _INCLUDE_NEW.sub(lambda match: " " * len(match.group(0)), code)


def _names_each_check(checks: str | None) -> bool:
    if checks is None:
        return False
    names = [name.strip() for name in checks.split(",")]
    return all(name and "*" not in name for name in names)


def _is_reason(line: str) -> bool:
    """A comment with words of its own, and not another NOLINT."""
    stripped = line.strip()
    is_comment = bool(_COMMENT_START.match(stripped)) or stripped.endswith("*/")
    words = _COMMENT_MARKERS.sub("", stripped)
    return is_comment and "NOLINT" not in words and any(character.isalpha() for character in words)


def _nolint_findings(where: str, text: str) -> list[Finding]:
    lines = text.split("\n")
    findings: list[Finding] = []
    for match in _NOLINT.finditer(text):
        line = _line_of(text, match.start())
        if not _names_each_check(match.group("checks")):
            message = "a NOLINT must name in parentheses each check it turns off, without '*'"
        elif line == 1 or not _is_reason(lines[line - 2]):
            message = "a NOLINT needs a comment with the reason on the line above"
        else:
            continue
        findings.append(Finding(NAME, where, f"line {line}: {message}"))
    return findings


def check_file(where: str, text: str) -> list[Finding]:
    code = _without_include_new(strip_comments_and_strings(text))
    findings = [
        Finding(NAME, where, f"line {_line_of(code, match.start())}: {rule.message}")
        for rule in _rules_for(where)
        for match in rule.pattern.finditer(code)
    ]
    findings += _nolint_findings(where, text)
    if where.startswith(_ALLOCATION_COUNTER_FOLDER):
        return findings
    findings += [
        Finding(NAME, where, f"line {_line_of(code, match.start())}: 'delete' is forbidden: use std::unique_ptr (INV-11)")
        for match in _DELETE.finditer(code)
        if _is_real_delete(code, match.start())
    ]
    return findings


_PRODUCT_FOLDERS = ("Engine", "Kit", "Games", "Tools")
_MODULE_COMMANDS = frozenset({"nexum_add_library", "nexum_add_program", "add_library", "add_executable"})
_MOST_COPIES = 2
# A class that only shows a member of its own is no copy: the member is another one in each class. Any other word in
# the body makes it count again (decision of the owner in slice 8).
_SHOWS_ITS_MEMBER = re.compile(r"\{ return m_\w+ ; \}")


def _modules(root: Path) -> list[str]:
    """The folders whose CMakeLists.txt declares a library or a program, the deepest first."""
    folders = [
        relative(root, file.parent)
        for folder in _PRODUCT_FOLDERS
        for file in iter_files(root / folder, "CMakeLists.txt")
        if any(command.name in _MODULE_COMMANDS for command in cmake_language.commands(read_text(file)))
    ]
    return sorted(folders, key=len, reverse=True)


def _is_test(where: str) -> bool:
    return "Tests" in where.split("/")


def _repeated_function_findings(root: Path) -> list[Finding]:
    modules = _modules(root)
    copies: defaultdict[tuple[str, str, str], dict[str, int]] = defaultdict(dict)
    for folder in _PRODUCT_FOLDERS:
        for file in iter_files(root / folder, ".cpp", ".hpp", ".h"):
            where = relative(root, file)
            module = next((module for module in modules if where.startswith(f"{module}/")), None)
            if module is None or _is_test(where):
                continue
            for function in cpp_functions.functions(read_text(file)):
                if not _SHOWS_ITS_MEMBER.fullmatch(function.body):
                    copies[module, function.name, function.body].setdefault(where, function.line)
    return [
        Finding(NAME, module, f"the function '{name}' has the same body in {len(files)} files: "
                + ", ".join(f"{where}:{line}" for where, line in files.items())
                + "; keep one function that the others call (docs/CONVENTIONS.md, P-0057)")
        for (module, name, _), files in copies.items()
        if len(files) > _MOST_COPIES
    ]


def run(root: Path) -> list[Finding]:
    findings: list[Finding] = []
    for folder in _SCANNED_FOLDERS:
        for file in iter_files(root / folder, ".cpp", ".hpp", ".h"):
            where = relative(root, file)
            if not where.startswith(_EXEMPT_FOLDER):
                findings.extend(check_file(where, read_text(file)))
    return findings + _repeated_function_findings(root)
