"""The red line: Engine and Kit know nothing of MU, and only the tools know the original file formats (INV-03, INV-08).

Each line of the terms file is "term", "term ; forbidden: folder, folder" or
"term ; forbidden: folder, folder ; allowed: Games/<Game>/Tools". Without the "forbidden:" part, the term is
forbidden in the red-line folders (RED_LINE). Folders are shell patterns, such as "Engine/*". The only exception
is the folder of the tools of each game (ADR 0043), which is compared part by part (repository.is_game_tool).
"""

from __future__ import annotations

import fnmatch
import re
from dataclasses import dataclass
from pathlib import Path

from .findings import Finding
from .repository import is_game_tool, iter_files, relative

NAME = "terms"
TERMS_FILE = "scripts/checks/forbidden_terms.txt"
RED_LINE = ("Engine/*", "Kit/*", "tests/architecture/*")
_FORBIDDEN_PREFIX = "forbidden:"
_ALLOWED_PREFIX = "allowed:"
_GAME_TOOLS = "Games/<Game>/Tools"


@dataclass(frozen=True)
class Term:
    text: str
    forbidden: tuple[str, ...]
    pattern: re.Pattern[str]
    allowed_in_game_tools: bool = False


class TermsFileError(ValueError):
    """A line of the terms file that cannot be read."""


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
    return Term(text, forbidden, pattern, allowed_in_game_tools)


def load_terms(root: Path) -> tuple[list[Term], list[Finding]]:
    terms: list[Term] = []
    problems: list[Finding] = []
    file = root / TERMS_FILE
    if not file.is_file():
        return terms, [Finding(NAME, TERMS_FILE, "the terms file is missing")]
    for number, line in enumerate(file.read_text(encoding="utf-8").splitlines(), start=1):
        content = line.strip()
        if not content or content.startswith("#"):
            continue
        try:
            terms.append(parse_line(content))
        except TermsFileError as error:
            problems.append(Finding(NAME, TERMS_FILE, f"line {number}: {error}"))
    return terms, problems


def _is_forbidden(term: Term, where: str) -> bool:
    if term.allowed_in_game_tools and is_game_tool(where):
        return False
    return any(fnmatch.fnmatch(where, place) for place in term.forbidden)


def run(root: Path) -> list[Finding]:
    terms, findings = load_terms(root)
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
                line = text.count("\n", 0, match.start()) + 1
                findings.append(
                    Finding(NAME, where, f"line {line}: the term '{term.text}' is not allowed here (INV-03, INV-08)")
                )
    return findings
