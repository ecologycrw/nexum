"""Finds the functions a C++ file defines, with the name and the body of each one (P-0057).

This is no compiler: it reads words and brackets. It knows the forms of a definition in a namespace or in a class,
constructors with an initializer list and operators included. A lambda belongs to the body it is written in.
Comments and preprocessor lines are left out, and both branches of an #if are read.
"""

from __future__ import annotations

import re
from collections.abc import Iterator
from dataclasses import dataclass

_TOKEN = re.compile(
    r"""
    (?P<skipped>\s+|//[^\n]*|/\*.*?\*/|^[ \t]*\#(?:\\\n|/\*.*?\*/|[^\n])*)
    | (?:u8|[uUL])?R"(?P<delimiter>[^()\s\\]{0,16})\(.*?\)(?P=delimiter)"
    | (?:u8|[uUL])?"(?:\\.|[^"\\\n])*"
    | (?:u8|[uUL])?'(?:\\.|[^'\\\n])+'
    | \.?\d(?:[eEpP][+-]|'?[\w.])*
    | [A-Za-z_]\w*
    | ::|->|<=|>=
    | .
    """,
    re.DOTALL | re.MULTILINE | re.VERBOSE,
)
_WORD = re.compile(r"[A-Za-z_]\w*")
_CLOSING = {"(": ")", "[": "]", "{": "}"}
# Words followed by parentheses that are not the parameters of a function.
_NOT_A_NAME = frozenset({"alignas", "decltype", "explicit", "noexcept", "requires", "__attribute__", "__declspec"})
_SCOPES = frozenset({"namespace", "class", "struct", "union", "extern"})


@dataclass(frozen=True)
class Function:
    name: str
    """Without the namespace or the class: 'Read' for Reader::Read."""
    body: str
    """The words of the body and of the initializer list, with one space between them and no comments."""
    line: int


@dataclass(frozen=True)
class _Signature:
    name: str
    at: int
    """The position of the name in the declaration."""
    initializers: int
    """The position of the ':' of the initializer list, or the end of the declaration."""


def functions(text: str) -> Iterator[Function]:
    """Each function the file defines, in order."""
    tokens = [match for match in _TOKEN.finditer(text) if match.group("skipped") is None]
    words = [token.group(0) for token in tokens]
    start = 0  # where the current declaration starts
    index = 0
    while index < len(words):
        word = words[index]
        if word in ("(", "["):
            index = _after_group(words, index)
        elif word != "{":
            index += 1
            if word in (";", "}"):
                start = index
        else:
            head = words[start:index]
            signature = _signature(head)
            if signature is None and _opens_a_scope(head):
                index += 1  # the declarations inside the namespace or the class are read as the others
                start = index
                continue
            end = _after_group(words, index)
            if signature is not None and not _starts_a_member(head, signature):
                body = " ".join([*head[signature.initializers:], *words[index:end]])
                line = text.count("\n", 0, tokens[start + signature.at].start()) + 1
                yield Function(signature.name, body, line)
                start = end
            index = end


def _opens_a_scope(head: list[str]) -> bool:
    outside = {head[index] for index in _outside_brackets(head)}
    return bool(outside & _SCOPES) and not outside & {"enum", "="}


def _signature(head: list[str]) -> _Signature | None:
    """The function that a declaration declares, or None when it declares something else."""
    for index in _outside_brackets(head):
        word = head[index]
        if word == "=":
            return None
        if word == "operator":
            # The first parentheses of operator() are its name.
            parameters = index + 3 if head[index + 1:index + 3] == ["(", ")"] else index + 1
            while parameters < len(head) and head[parameters] != "(":
                parameters += 1
            return _Signature(" ".join(head[index:parameters]), index, _initializers(head, parameters))
        if word == "(" and index > 0 and _WORD.fullmatch(head[index - 1]) and head[index - 1] not in _NOT_A_NAME:
            destructor = "~" if head[index - 2:index - 1] == ["~"] else ""
            return _Signature(destructor + head[index - 1], index - 1, _initializers(head, index))
    return None


def _initializers(head: list[str], parameters: int) -> int:
    return next((index for index in _outside_brackets(head) if index > parameters and head[index] == ":"), len(head))


def _starts_a_member(head: list[str], signature: _Signature) -> bool:
    """Whether the next '{' is the value of a member in the initializer list, as in 'Reader() : m_bytes{} {}'."""
    return signature.initializers < len(head) and (head[-1] == ">" or bool(_WORD.fullmatch(head[-1])))


def _outside_brackets(words: list[str]) -> Iterator[int]:
    """The positions outside every bracket and every template argument. A group of brackets gives only its opening."""
    index = 0
    angles = 0
    while index < len(words):
        word = words[index]
        if angles == 0:
            yield index
        if word in _CLOSING:
            index = _after_group(words, index)
            continue
        if word == "<" and words[index - 1:index] != ["operator"]:
            angles += 1
        elif word == ">" and angles > 0:
            angles -= 1
        index += 1


def _after_group(words: list[str], opening: int) -> int:
    """The position after the bracket that closes the one at 'opening', or the end when none does."""
    close = _CLOSING[words[opening]]
    depth = 0
    for index in range(opening, len(words)):
        if words[index] == words[opening]:
            depth += 1
        elif words[index] == close:
            depth -= 1
            if depth == 0:
                return index + 1
    return len(words)
