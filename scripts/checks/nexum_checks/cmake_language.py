"""Reads CMake files by the lexical rules of the CMake language (cmake-language(7)).

A '#' inside a quoted argument is text, and a bracket ('[[ ]]', '[=[ ]=]', ...) holds everything up to its own closing
bracket, lines included: after a '#' it is a bracket comment, anywhere else a bracket argument.
"""

from __future__ import annotations

import bisect
import re
from collections.abc import Iterator
from dataclasses import dataclass

_BRACKET_OPEN = re.compile(r"\[(?P<level>=*)\[")
_TOKEN = re.compile(
    r"""
    (?P<parenthesis>[()])
    | "(?P<quoted>(?:\\.|[^"\\])*)"
    | \[(?P<level>=*)\[(?P<bracket>.*?)\](?P=level)\]
    | (?P<unquoted>(?:\\.|"(?:\\.|[^"\\])*"|[^\s()"\\])+)
    """,
    re.VERBOSE | re.DOTALL,
)
_IDENTIFIER = re.compile(r"[A-Za-z_][A-Za-z0-9_]*")


@dataclass(frozen=True)
class Argument:
    text: str
    """The argument without its quotes or brackets."""
    line: int


@dataclass(frozen=True)
class Command:
    name: str
    """In lower case: CMake does not tell the case of a command name apart."""
    arguments: tuple[Argument, ...]
    line: int


def line_comments(text: str) -> Iterator[tuple[int, str]]:
    """The line of each line comment, counted from 1 as in Command.line, and the text after its '#'."""
    line_starts = _line_starts(text)
    for start, end, is_line_comment in _comments(text):
        if is_line_comment:
            yield bisect.bisect_right(line_starts, start), text[start + 1:end]


def without_comments(text: str) -> str:
    """The text with every comment turned into spaces. The ends of line stay, so each line keeps its number."""
    parts: list[str] = []
    position = 0
    for start, end, _ in _comments(text):
        parts += (text[position:start], re.sub(r"[^\n]", " ", text[start:end]))
        position = end
    parts.append(text[position:])
    return "".join(parts)


def commands(text: str) -> Iterator[Command]:
    """Each command of the file, in order, with its arguments. The parentheses inside the arguments, as in
    if((A) AND B), are not arguments."""
    code = without_comments(text)
    line_starts = _line_starts(code)
    pending: tuple[str, int] | None = None  # a word that is the name of a command if a "(" follows it
    current: tuple[str, int] | None = None  # the command being read
    arguments: list[Argument] = []
    depth = 0
    for token in _TOKEN.finditer(code):
        line = bisect.bisect_right(line_starts, token.start())
        parenthesis = token.group("parenthesis")
        if current is None:
            if parenthesis == "(" and pending is not None:
                current, arguments, depth, pending = pending, [], 1, None
            else:
                word = token.group("unquoted")
                pending = (word.lower(), line) if word is not None and _IDENTIFIER.fullmatch(word) else None
        elif parenthesis is not None:
            depth += 1 if parenthesis == "(" else -1
            if depth == 0:
                yield Command(current[0], tuple(arguments), current[1])
                current = None
        else:
            text_of = next(group for group in token.group("quoted", "bracket", "unquoted") if group is not None)
            arguments.append(Argument(text_of, line))


def _line_starts(text: str) -> list[int]:
    """Where each line starts: the line of a position, counted from 1, is bisect_right(line_starts, position)."""
    return [0, *(match.end() for match in re.finditer("\n", text))]


def _comments(text: str) -> Iterator[tuple[int, int, bool]]:
    """The start and the end of each comment, and whether it is a line comment (or else a bracket comment)."""
    index = 0
    while index < len(text):
        char = text[index]
        if char == "\\":
            index += 2
        elif char == '"':
            index = _end_of_quoted_argument(text, index + 1)
        elif char in "#[":
            bracket = _BRACKET_OPEN.match(text, index + 1 if char == "#" else index)
            if bracket:
                closing = f"]{bracket.group('level')}]"
                end = text.find(closing, bracket.end())
                end = len(text) if end < 0 else end + len(closing)
                if char == "#":
                    yield index, end, False
                index = end
            elif char == "#":
                end = text.find("\n", index)
                end = len(text) if end < 0 else end
                yield index, end, True
                index = end
            else:
                index += 1
        else:
            index += 1


def _end_of_quoted_argument(text: str, index: int) -> int:
    while index < len(text):
        if text[index] == "\\":
            index += 2
        elif text[index] == '"':
            return index + 1
        else:
            index += 1
    return len(text)
