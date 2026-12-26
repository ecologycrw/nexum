"""Reads the log of the OpenMU test server and refuses any sign against a walk (CA-19 and CA-20 of slice 9).

With the server of compose.yaml up:

    py tests/integration/openmu/server_log.py                     reads the log of the server
    py tests/integration/openmu/server_log.py --save FILE         only keeps the log so far in FILE
    py tests/integration/openmu/server_log.py --after FILE        reads only what came after that
    py tests/integration/openmu/server_log.py --log FILE          reads a log kept in a file, instead of the server

It refuses each line of a level other than Information, Debug and Verbose, whatever it is about, because a line does
not say of which account it is; and, of any level, the ones about the pace of a walk, which the server writes as
Information while it only observes it. A line without a level, as the one of a program that crashed, is refused too.

A log that is not whole proves nothing, so it has to have the lines of the start of the server, and, with --after, to
begin with the log that was kept: the server did not start again in between.

The format of the lines is the one of appsettings.json of OpenMU, and the texts, of its PlayerMovement.cs and
WalkSpeedCheck.cs (MIT), checked against the ones inside the 0.10.1 image.

The exit code: 0, nothing to refuse; 1, some line was refused; 2, the log cannot be read or is not whole.
"""
from __future__ import annotations

import argparse
import re
import subprocess
import sys
from collections.abc import Sequence
from dataclasses import dataclass, field
from pathlib import Path

COMPOSE = Path(__file__).resolve().parent / "compose.yaml"

# "2026-12-26 18:27:10.469 +00:00 [Information] [MUnique.OpenMU.ConnectServer.ClientListener] Client Listener started"
ENTRY = re.compile(r"\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}\.\d{3} [+-]\d{2}:\d{2} "
                   r"\[(?P<level>\w+)\] \[[^\]]*\] ?(?P<text>.*)")
QUIET_LEVELS = frozenset({"Information", "Debug", "Verbose"})
PACE = re.compile(r"Walk pace observation|speedhack", re.IGNORECASE)
# What the server writes when it starts, in this order: its first line, and the one that says that it takes the client.
START = ("Creating host...", "Client Listener started, Port 44406")
MOST_SHOWN = 20


class LogError(Exception):
    """The log cannot be read, or is not whole."""


@dataclass
class Entry:
    """An entry of the log: its first line and the ones below it that have no level, as the ones of an exception."""

    first: str
    level: str | None
    text: str
    more: list[str] = field(default_factory=list)

    @property
    def lines(self) -> list[str]:
        return [self.first, *self.more]

    @property
    def is_refused(self) -> bool:
        return self.level not in QUIET_LEVELS or bool(self.more) or PACE.search(self.text) is not None


def read_entries(text: str) -> list[Entry]:
    entries: list[Entry] = []
    for line in text.split("\n"):
        if found := ENTRY.fullmatch(line):
            entries.append(Entry(line, found["level"], found["text"]))
        elif not line.strip():
            continue
        elif entries:
            entries[-1].more.append(line)
        else:
            entries.append(Entry(line, None, line))
    return entries


def check_start(entries: Sequence[Entry]) -> None:
    """Refuses a log whose beginning is missing: the lines of a walk may be missing too."""
    if not entries or entries[0].text != START[0]:
        raise LogError(f'the log does not begin with "{START[0]}", the first line of the server')
    if not any(entry.text == START[1] for entry in entries):
        raise LogError(f'the log does not have "{START[1]}": the server is not ready')


def entries_to_check(log: str, before: str | None) -> list[Entry]:
    """The entries of the whole log, or only the ones that came after an older copy of it."""
    entries = read_entries(log)
    check_start(entries)
    if before is None:
        return entries
    if not log.startswith(before) or not before.endswith("\n"):
        raise LogError("the log does not begin with the one that was kept: the server started again, or is another one")
    return read_entries(log[len(before):])


def report(entries: Sequence[Entry]) -> tuple[bool, str]:
    """Whether nothing was refused, and what to show."""
    refused = [entry for entry in entries if entry.is_refused]
    if not refused:
        return True, f"the log of the server has nothing against the walk, in {len(entries)} entries"
    lines = [line for entry in refused for line in entry.lines]
    shown = [f"  {line}" for line in lines[:MOST_SHOWN]]
    if len(lines) > MOST_SHOWN:
        shown.append(f"  and {len(lines) - MOST_SHOWN} more lines")
    return False, "\n".join([f"the log of the server has {len(refused)} refused of {len(entries)} entries:", *shown])


def read_server() -> str:
    """The whole log of the container, since it was created."""
    command = ["docker", "compose", "-f", str(COMPOSE), "logs", "--no-color", "--no-log-prefix"]
    try:
        done = subprocess.run(command, capture_output=True, check=False)
    except OSError as error:
        raise LogError(f"could not run docker: {error}") from error
    if done.returncode != 0:
        raise LogError("docker did not give the log of the server: " + decoded(done.stderr).strip())
    return decoded(done.stdout)


def read_file(path: Path) -> str:
    try:
        return decoded(path.read_bytes())
    except OSError as error:
        raise LogError(f"could not read {path.name}: {error.strerror}") from error


def decoded(content: bytes) -> str:
    return content.decode("utf-8-sig", errors="replace").replace("\r\n", "\n")


def main(arguments: Sequence[str]) -> int:
    parser = argparse.ArgumentParser(description="Refuses any sign against a walk in the log of the OpenMU server.")
    parser.add_argument("--log", type=Path, metavar="FILE", help="a log kept in a file, instead of the server's")
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--save", type=Path, metavar="FILE", help="only keep the log so far in FILE")
    group.add_argument("--after", type=Path, metavar="FILE", help="check only what came after the log kept in FILE")
    options = parser.parse_args(arguments)
    try:
        log = read_file(options.log) if options.log else read_server()
        if options.save:
            check_start(read_entries(log))
            options.save.write_bytes(log.encode("utf-8"))
            print("the log of the server so far was kept")
            return 0
        passed, text = report(entries_to_check(log, read_file(options.after) if options.after else None))
    except LogError as error:
        print(f"the log of the server proves nothing: {error}")
        return 2
    print(text)
    return 0 if passed else 1


if __name__ == "__main__":
    # An entry may have a letter that the terminal of Windows cannot show.
    sys.stdout.reconfigure(errors="backslashreplace")
    sys.exit(main(sys.argv[1:]))
