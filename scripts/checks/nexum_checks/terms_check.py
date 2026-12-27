"""The red line: Engine and Kit know nothing of MU, and only the tools know the original file formats (INV-03, INV-08).

Each line of the terms file is "term", "term ; forbidden: folder, folder" or
"term ; forbidden: folder, folder ; allowed: Games/<Game>/Tools". Without the "forbidden:" part, the term is
forbidden in the red-line folders (RED_LINE). Folders are shell patterns, such as "Engine/*". The only exception
is the folder of the tools of each game (ADR 0043), which is compared part by part (repository.is_game_tool).

A hexadecimal term, such as "0xc1", is also refused written in binary, with any separators and leading zeros
(P-0031). A use of the same number with another meaning goes on the list of exceptions, one line of one file each,
with the reason. The list frees only the binary spelling, and an exception that matches nothing is refused, so the
list never keeps an old line.

A whole number of 1,000 or more in the code of the engine or of the kit, tests included, is refused when the code of
Games/ has the same number, in decimal or in hexadecimal (P-0056). Powers of two, their neighbors and the multiples
of 1,000 mean nothing by themselves and are left out, and so are comments and texts. A use with another meaning goes
on the same list of exceptions, with the number in place of the term.
"""

from __future__ import annotations

import fnmatch
import re
from collections.abc import Iterator
from dataclasses import dataclass
from pathlib import Path

from .findings import Finding
from .repository import is_game_tool, iter_files, read_text, relative

NAME = "terms"
TERMS_FILE = "scripts/checks/forbidden_terms.txt"
EXCEPTIONS_FILE = "scripts/checks/terms_exceptions.txt"
RED_LINE = ("Engine/*", "Kit/*", "tests/architecture/*")
_FORBIDDEN_PREFIX = "forbidden:"
_ALLOWED_PREFIX = "allowed:"
_GAME_TOOLS = "Games/<Game>/Tools"
_HEXADECIMAL = re.compile(r"0x[0-9a-f]+")
# A binary number of C++ ('), Python (_) and most other languages, not the end of a longer word.
_BINARY = re.compile(r"(?<![0-9a-z_])0b[01](?:['_]?[01])*", re.IGNORECASE)
_NUMBER_FOLDERS = ("Engine", "Kit")
_CODE_FILES = (".cpp", ".hpp", ".h", ".inc", ".hlsl", ".hlsli")
_SMALLEST_NUMBER = 1000
_ROUND_NUMBER = 1000
# Words, texts and comments come before the numbers, so that a digit inside one of them is no number of its own.
_CODE = re.compile(
    r"""
    //[^\n]* | /\*.*?\*/
    | (?:u8|[uUL])?R"(?P<delimiter>[^()\s\\]{0,16})\(.*?\)(?P=delimiter)"
    | (?:u8|[uUL])?"(?:\\.|[^"\\\n])*"
    | (?:u8|[uUL])?'(?:\\.|[^'\\\n])+'
    | [A-Za-z_]\w*
    | (?P<number>\.?\d(?:[eEpP][+-]|'?[\w.])*)
    """,
    re.DOTALL | re.VERBOSE,
)
_WHOLE_NUMBER = re.compile(r"(?P<digits>0x[0-9a-f]+|[1-9][0-9]*)(?:u?(?:ll?|z)?|(?:ll?|z)u)", re.IGNORECASE)
_PLACE = re.compile(r"(?P<path>[^:]+):(?P<line>[1-9][0-9]*)")


@dataclass(frozen=True)
class Term:
    text: str
    forbidden: tuple[str, ...]
    pattern: re.Pattern[str]
    allowed_in_game_tools: bool = False
    value: int | None = None


@dataclass(frozen=True)
class TermException:
    """The binary spelling of one hexadecimal term, or one number of the game, freed on one line of one file."""

    path: str
    line: int
    term: str
    """The hexadecimal term, or the number in decimal, without separators."""
    reason: str
    number: int
    """The line of the exception in its own file."""
    is_number: bool = False

    @property
    def key(self) -> tuple[str, int, str]:
        return self.path, self.line, self.term


class TermsFileError(ValueError):
    """A line of the terms file or of the exceptions that cannot be read."""


def _forbidden_places(part: str) -> tuple[str, ...]:
    part = part.strip()
    if not part.startswith(_FORBIDDEN_PREFIX):
        raise TermsFileError("after ';' write 'forbidden: folder, folder'")
    forbidden = tuple(place.strip() for place in part[len(_FORBIDDEN_PREFIX):].split(",") if place.strip())
    if not forbidden:
        raise TermsFileError("there is no folder after 'forbidden:'")
    return forbidden


def _allows_game_tools(part: str) -> bool:
    part = part.strip()
    if not part.startswith(_ALLOWED_PREFIX):
        raise TermsFileError(f"after the second ';' write '{_ALLOWED_PREFIX} {_GAME_TOOLS}'")
    if part[len(_ALLOWED_PREFIX):].strip() != _GAME_TOOLS:
        raise TermsFileError(f"the only folder after '{_ALLOWED_PREFIX}' is {_GAME_TOOLS}")
    return True


def parse_line(content: str) -> Term:
    text, *parts = content.split(";")
    try:
        text = text.strip().lower()
        if not text:
            raise TermsFileError("empty term")
        if len(parts) > 2:
            raise TermsFileError("a line has at most two ';'")
        forbidden = _forbidden_places(parts[0]) if parts else RED_LINE
        allowed_in_game_tools = len(parts) == 2 and _allows_game_tools(parts[1])
    except TermsFileError as error:
        raise TermsFileError(f"{error} (in '{content}')") from None
    pattern = re.compile(rf"(?<![a-z0-9]){re.escape(text)}(?![a-z0-9])", re.IGNORECASE)
    value = int(text, 16) if _HEXADECIMAL.fullmatch(text) else None
    return Term(text, forbidden, pattern, allowed_in_game_tools, value)


def _lines(text: str):
    for number, line in enumerate(text.splitlines(), start=1):
        content = line.strip()
        if content and not content.startswith("#"):
            yield number, content


def load_terms(root: Path) -> tuple[list[Term], list[Finding]]:
    terms: list[Term] = []
    problems: list[Finding] = []
    file = root / TERMS_FILE
    if not file.is_file():
        return terms, [Finding(NAME, TERMS_FILE, "the terms file is missing")]
    for number, content in _lines(file.read_text(encoding="utf-8")):
        try:
            terms.append(parse_line(content))
        except TermsFileError as error:
            problems.append(Finding(NAME, TERMS_FILE, f"line {number}: {error}"))
    return terms, problems


def _whole_number(written: str) -> int | None:
    """The value of a decimal or hexadecimal number of C++, or None for a fraction and for other bases."""
    match = _WHOLE_NUMBER.fullmatch(written.replace("'", ""))
    if match is None:
        return None
    digits = match["digits"]
    return int(digits, 16) if digits[:2] in ("0x", "0X") else int(digits)


def _may_name_the_game(value: int) -> bool:
    if value < _SMALLEST_NUMBER or value % _ROUND_NUMBER == 0:
        return False
    return all(near & (near - 1) for near in (value - 1, value, value + 1))


def parse_exception(content: str, number: int, hexadecimal_terms: set[str]) -> TermException:
    parts = [part.strip() for part in content.split(";")]
    try:
        place = _PLACE.fullmatch(parts[0]) if len(parts) == 3 else None
        if place is None:
            raise TermsFileError("write 'path:line ; term ; reason'")
        term = parts[1].lower()
        value = None if term in hexadecimal_terms else _whole_number(term)
        if value is not None and _may_name_the_game(value):
            term = str(value)
        elif value is not None and value >= _SMALLEST_NUMBER:
            raise TermsFileError(f"the check never refuses the number '{parts[1]}'")
        elif term not in hexadecimal_terms:
            raise TermsFileError(f"'{parts[1]}' is not a hexadecimal term of {TERMS_FILE}")
        if not parts[2]:
            raise TermsFileError("the reason is missing")
    except TermsFileError as error:
        raise TermsFileError(f"{error} (in '{content}')") from None
    return TermException(place["path"].strip(), int(place["line"]), term, parts[2], number, value is not None)


def load_exceptions(text: str, terms: list[Term]) -> tuple[list[TermException], list[Finding]]:
    hexadecimal_terms = {term.text for term in terms if term.value is not None}
    exceptions: list[TermException] = []
    problems: list[Finding] = []
    first_line: dict[tuple[str, int, str], int] = {}
    for number, content in _lines(text):
        try:
            exception = parse_exception(content, number, hexadecimal_terms)
        except TermsFileError as error:
            problems.append(Finding(NAME, EXCEPTIONS_FILE, f"line {number}: {error}"))
            continue
        if exception.key in first_line:
            problems.append(Finding(NAME, EXCEPTIONS_FILE, f"line {number}: the same exception is on line "
                                                           f"{first_line[exception.key]} (in '{content}')"))
            continue
        first_line[exception.key] = number
        exceptions.append(exception)
    return exceptions, problems


def _read_exceptions(root: Path, terms: list[Term]) -> tuple[list[TermException], list[Finding]]:
    # Without the file there is no exception, and every binary spelling and every number of the game is refused.
    file = root / EXCEPTIONS_FILE
    return load_exceptions(file.read_text(encoding="utf-8"), terms) if file.is_file() else ([], [])


def _is_forbidden(term: Term, where: str) -> bool:
    if term.allowed_in_game_tools and is_game_tool(where):
        return False
    return any(fnmatch.fnmatch(where, place) for place in term.forbidden)


def _line_of(text: str, at: int) -> int:
    return text.count("\n", 0, at) + 1


def _binary_findings(where: str, text: str, by_value: dict[int, Term], excepted: set[tuple[str, int, str]],
                     used: set[tuple[str, int, str]]) -> list[Finding]:
    findings: list[Finding] = []
    refused: set[str] = set()
    for match in _BINARY.finditer(text):
        term = by_value.get(int(re.sub(r"['_]", "", match.group()[2:]), 2))
        if term is None:
            continue
        key = (where, _line_of(text, match.start()), term.text)
        if key in excepted:
            used.add(key)
            continue
        if term.text in refused:
            continue
        refused.add(term.text)
        findings.append(Finding(NAME, where, f"line {key[1]}: the term '{term.text}' is not allowed here, not even "
                                             f"written in binary ({match.group()}); a use with another meaning "
                                             f"needs an exception in {EXCEPTIONS_FILE} (INV-03, INV-08)"))
    return findings


def _numbers(root: Path, folder: str) -> Iterator[tuple[str, int, int, str]]:
    """The path, the line, the value and the spelling of each number of a folder that may name the game."""
    for file in iter_files(root / folder, *_CODE_FILES):
        text = read_text(file)
        for match in _CODE.finditer(text):
            value = _whole_number(match["number"]) if match["number"] else None
            if value is not None and _may_name_the_game(value):
                yield relative(root, file), _line_of(text, match.start()), value, match["number"]


def _number_findings(root: Path, excepted: set[tuple[str, int, str]],
                     used: set[tuple[str, int, str]]) -> list[Finding]:
    in_the_game: dict[int, str] = {}
    for where, line, value, _ in _numbers(root, "Games"):
        in_the_game.setdefault(value, f"{where}:{line}")
    findings: list[Finding] = []
    refused: set[tuple[str, int]] = set()
    for folder in _NUMBER_FOLDERS:
        for where, line, value, written in _numbers(root, folder):
            key = (where, line, str(value))
            if value not in in_the_game:
                continue
            if key in excepted:
                used.add(key)
                continue
            if (where, value) in refused:
                continue
            refused.add((where, value))
            findings.append(Finding(NAME, where, f"line {line}: the number {written} is also in the code of the game, "
                                                 f"at {in_the_game[value]}; use a number of the engine's own, and a "
                                                 f"use with another meaning needs an exception in {EXCEPTIONS_FILE} "
                                                 "(INV-03, P-0056)"))
    return findings


def _describe_unused(exception: TermException) -> str:
    missing = (f"no number {exception.term} that is also in the code of Games/" if exception.is_number
               else f"no '{exception.term}' written in binary")
    return (f"line {exception.number}: the exception matches nothing: {exception.path}:{exception.line} has "
            f"{missing}; remove it or fix its line")


def run(root: Path) -> list[Finding]:
    terms, findings = load_terms(root)
    exceptions, problems = _read_exceptions(root, terms)
    findings += problems
    excepted = {exception.key for exception in exceptions}
    used: set[tuple[str, int, str]] = set()
    for file in iter_files(root):
        where = relative(root, file)
        applicable = [term for term in terms if _is_forbidden(term, where)]
        if not applicable:
            continue
        content = file.read_bytes()
        if b"\0" in content:
            continue
        text = content.decode("utf-8", errors="replace")
        for term in applicable:
            match = term.pattern.search(text)
            if match:
                findings.append(
                    Finding(NAME, where, f"line {_line_of(text, match.start())}: the term '{term.text}' is not "
                                         "allowed here (INV-03, INV-08)")
                )
        by_value = {term.value: term for term in applicable if term.value is not None}
        if by_value:
            findings += _binary_findings(where, text, by_value, excepted, used)
    findings += _number_findings(root, excepted, used)
    findings += [Finding(NAME, EXCEPTIONS_FILE, _describe_unused(exception))
                 for exception in exceptions if exception.key not in used]
    return findings
