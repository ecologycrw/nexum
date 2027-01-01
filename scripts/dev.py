#!/usr/bin/env python3
"""The single entry point for building and verifying the Nexum.

Usage: py scripts/dev.py [--compiler gcc] <command>  (use python3 on Linux and macOS)

  verify     everything: format, build, tests, sanitizers, player build, static analysis and checks
  quick      format, build, tests and checks (runs before each commit)
  configure  prepares the build folder and the third-party libraries
  build      compiles the engine, the kit and the MU module
  test       runs the automated tests
  sanitize   compiles and runs the tests with the memory sanitizers (Windows and Linux with Clang)
  release    compiles and tests the player build, without the authoring mode
  one        compiles one target and runs only its tests (below)
  format     checks the C++ formatting (--fix corrects it)
  tidy       runs the static analysis
  checks     runs the repository checks in scripts/checks
  pytests    runs the tests of the checks and of the hooks
  vcpkg-baseline  prints the vcpkg version pinned by this repository

--compiler gcc uses GCC instead of Clang on Linux.

Outside the CI, each command's output goes to build/dev-last.log and only its numbers are shown: tests passed, build
steps, lines with warnings. A command that fails is shown in full. --full shows everything, as the CI always does.

Outside the CI, some test programs run at the same time (TEST_JOBS), in an order drawn by a seed that is shown (P-0061);
--seed N repeats the order in which they start. And quick runs only the repository checks when the
last whole verify approved exactly the same content (P-0060). Any difference, even in a document, runs everything.

one takes a build target, such as muonline_tests or MuClient, or the name of one test of CTest, and compiles only what
its tests run (P-0072). --label NAME, in place of the target, runs the tests with that label. --case TEXT runs only the
cases of doctest with the text in their name, --sanitize uses the build with the memory sanitizers, and --repeat N runs
the tests N times and stops at the first failure.

This file is a protected "trava" (see AGENTS.md).
"""

from __future__ import annotations

import argparse
import concurrent.futures
import difflib
import functools
import json
import os
import platform
import random
import re
import shutil
import subprocess
import sys
import tempfile
import time
from collections.abc import Callable, Sequence, Set
from pathlib import Path
from typing import NamedTuple

ROOT = Path(__file__).resolve().parent.parent
IS_WINDOWS = platform.system() == "Windows"
TIDY_FOLDERS = ("Engine", "Kit", "Games", "Tools", "tests")
# The warning options of the Linux build (cmake/NexumModule.cmake), where they are errors. With the MSVC commands,
# clang-tidy reads -Wall as /Wall, every warning Clang knows, so it stays out: the /W4 of those commands already
# matches -Wall -Wextra. -Wshadow-all takes the place of -Wshadow, which in GCC also refuses a parameter of a
# constructor with the name of a field of the class, and in Clang does not (P-0062).
LINUX_WARNINGS = ("-Wextra", "-Wpedantic", "-Wconversion", "-Wsign-conversion", "-Wshadow-all")
# --checks adds to the Checks of .clang-tidy. The sources keep its rules and get the compiler warnings; the tests get
# only the warnings. With no rule of its own, clang-tidy answers "No checks enabled" and analyzes nothing, so one rule
# of .clang-tidy that never fires in the tests stays on with them.
SOURCE_CHECKS = "clang-diagnostic-*"
TEST_CHECKS = "-*,clang-diagnostic-*,misc-unconventional-assign-operator"
# How many test programs run at the same time on a developer's computer (P-0060), measured for the time and the memory.
# A program that fails on a busy computer, because it limits a time, runs alone (RUN_SERIAL, in its CMakeLists.txt).
TEST_JOBS = 4
# The command that builds and tests each kind of build alone, to repeat a failure with the seed of its order (P-0061).
KIND_COMMANDS = {"dev": "test", "asan": "sanitize", "release": "release"}
# The option --case for the main function of the test programs (tests/support/DoctestMain.cpp): CTest gives a program no
# argument of its caller.
TEST_CASE_VARIABLE = "NEXUM_TEST_CASE"
# The language of the messages of the compiler of Windows: English, on a computer in any language (P-0076). Ninja learns
# from a line of them which headers a file includes. With accents, as in Portuguese, the bytes of that line change with
# the code page of the console, and an object whose line Ninja did not know would never be compiled again.
MESSAGES_LANGUAGE = {"VSLANG": "1033"}
# The content that the last whole verify approved, so that the commit right after it does not prove the same again.
VERIFIED_PATH = ROOT / "build" / "verified-content.txt"


def system_name(platform_name: str) -> str:
    """The first word of the preset names: windows, linux or macos."""
    return {"Windows": "windows", "Darwin": "macos"}.get(platform_name, "linux")


SYSTEM = system_name(platform.system())


class StepFailed(Exception):
    """A verification step did not pass."""


def preset_name(system: str, compiler: str, kind: str) -> str:
    """The CMake preset for this system, compiler and kind of build (dev, asan or release)."""
    if compiler == "gcc":
        if system != "linux" or kind != "dev":
            raise StepFailed("GCC is used only on Linux, for the dev build (CMakePresets.json).")
        return "linux-gcc-dev"
    return f"{system}-{kind}"


def has_sanitizers(system: str, compiler: str) -> bool:
    """The sanitizers run with MSVC on Windows and with Clang on Linux (docs/adr/0014-*.md)."""
    return compiler == "default" and system in ("windows", "linux")


def without_git_variables(environment: dict[str, str]) -> dict[str, str]:
    """Git hooks export variables that would redirect the Git commands of the tests to this repository."""
    return {name: value for name, value in environment.items() if not name.upper().startswith("GIT_")}


def in_ci() -> bool:
    return bool(os.environ.get("CI"))


def ctest_command(preset: str, ci: bool, seed: int | None = None) -> list[str]:
    """The CI runs one test program at a time, in the usual order, as a second look at what passed in parallel on the
    computer. There, a seed draws the order, so that two programs that disturb each other show up sooner (P-0061)."""
    if ci:
        return ["ctest", "--preset", preset]
    drawn = [] if seed is None else ["--schedule-random", "--schedule-random-seed", str(seed)]
    return ["ctest", "--preset", preset, "--parallel", str(TEST_JOBS), *drawn]


def can_draw_the_order(environment: dict[str, str]) -> bool:
    """Whether this CTest takes a seed. Without one, a failure could not be repeated, so an older CTest draws nothing."""
    shown = subprocess.run(["ctest", "--help"], env=environment, capture_output=True, text=True, errors="replace",
                           check=False)
    return "--schedule-random-seed" in shown.stdout


class ListedTest(NamedTuple):
    """A test of CTest, with its labels and the targets whose programs it runs."""

    name: str
    labels: Set[str]
    programs: Set[str]


def read_targets(listing: str) -> set[str]:
    """The targets in the answer of "cmake --build --target help", where Ninja writes "name: rule". It lists files too,
    which have a point or a folder in the name."""
    return set(re.findall(r"^([\w-]+): ", listing, re.MULTILINE))


def read_tests(listing: str, targets: Set[str]) -> list[ListedTest]:
    """The tests in the answer of "ctest --show-only=json-v1". The file of a program has the name of its target, alone in
    the command or at the end of an option of a script, such as -DPROGRAM=. CTest leaves out the command of a program
    that was never compiled; the test then has the name of its target (nexum_add_tests, cmake/NexumModule.cmake)."""
    tests = []
    for test in json.loads(listing)["tests"]:
        properties = {item["name"]: item["value"] for item in test.get("properties", [])}
        programs = {Path(argument).stem for argument in test.get("command", [test["name"]])}
        tests.append(ListedTest(test["name"], set(properties.get("LABELS", [])), programs & targets))
    return tests


def chosen_tests(tests: Sequence[ListedTest], targets: Set[str], name: str | None, label: str | None) -> list[str]:
    """The names of the tests that one runs: those with the label, those that use the program of the target, or the test
    with this name."""
    if label is not None:
        return [test.name for test in tests if label in test.labels]
    if name in targets:
        return [test.name for test in tests if name in test.programs]
    return [test.name for test in tests if test.name == name]


def no_test_message(tests: Sequence[ListedTest], targets: Set[str], name: str | None, label: str | None) -> str:
    """Why one has nothing to run, with the names that exist."""
    if label is not None:
        labels = sorted({known for test in tests for known in test.labels})
        return f"No test has the label {label}. The labels of this build: {', '.join(labels)}."
    if name in targets:
        return f"No test uses {name}, so there is nothing to choose or to repeat."
    similar = difflib.get_close_matches(name or "", {*targets, *(test.name for test in tests)})
    hint = f" Similar names: {', '.join(similar)}." if similar else ""
    return f"{name} is neither a target of this build nor a test of CTest.{hint}"


def doctest_filter(text: str) -> str:
    """The filter of doctest for the cases with this text in their name. A comma separates two filters, so it is
    escaped: without that, a name with a comma would run no case and end with success."""
    escaped = text.replace("\\", "\\\\").replace(",", "\\,")
    return f"*{escaped}*"


_CASES_THAT_RAN = re.compile(r"^(?:\d+: )?\[doctest\] test cases:\s*(\d+)", re.MULTILINE)
_SKIPPED_TEST = re.compile(r"^\s*\d+ - (\S+) \(Skipped\)", re.MULTILINE)


def refuse_an_empty_run(output: str, names: Sequence[str], case: str | None) -> None:
    """A program without the case that was asked, and a test that was skipped, end with success and prove nothing."""
    if case is not None and not any(int(count) for count in _CASES_THAT_RAN.findall(output)):
        raise StepFailed(f'No case ran: none has "{case}" in its name, or these tests are not programs of doctest.')
    if set(names) <= set(_SKIPPED_TEST.findall(output)):
        raise StepFailed("Every test was skipped, and a skipped test proves nothing. docs/setup/DEV.md says what the "
                         "tests with the server and with the real files need.")


_HEADERS_LINE = re.compile(rb"^msvc_deps_prefix = (.*)$", re.MULTILINE)
_OBJECT_WITHOUT_HEADERS = re.compile(r"^(\S.*): #deps 0, .*\(VALID\)$", re.MULTILINE)
_INCLUDE = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]', re.MULTILINE)
_INCLUDE_FOLDER = re.compile(r'(?:^|\s)[-/](?:external:)?I\s*(?:"([^"]+)"|(\S+))')


def knows_the_headers_in_any_console(folder: Path) -> bool:
    """Whether the line that Ninja looks for in the messages of the compiler, which CMake wrote when it configured the
    folder, has the same bytes in every code page. The other compilers write a file instead, and have no line."""
    rules = folder / "CMakeFiles" / "rules.ninja"
    return not rules.exists() or all(line.isascii() for line in _HEADERS_LINE.findall(rules.read_bytes()))


def includes_a_header(command: dict[str, str]) -> bool:
    """Whether the source of this command of compile_commands.json includes a header that can change. Ninja leaves out
    the ones of the compiler and of Windows, which are in no folder of the command."""
    source = Path(command["file"])
    folders = [source.parent, *(Path(quoted or plain) for quoted, plain in _INCLUDE_FOLDER.findall(command["command"]))]
    names = _INCLUDE.findall(source.read_text(encoding="utf-8", errors="replace"))
    return any((folder / name).is_file() for name in names for folder in folders)


def objects_without_headers(listing: str, folder: Path) -> list[str]:
    """The objects in the answer of "ninja -t deps" that a change in a header would never compile again: their source
    includes one, and Ninja knows none."""
    empty = _OBJECT_WITHOUT_HEADERS.findall(listing)
    if not empty:
        return []
    commands = {(folder / command["output"]).resolve(): command
                for command in json.loads((folder / "compile_commands.json").read_text(encoding="utf-8"))}
    return [name for name in empty
            if (command := commands.get((folder / name).resolve())) is None or includes_a_header(command)]


def content_tree(root: Path = ROOT) -> str | None:
    """The Git tree of every file of the folder, the new ones included and the ignored ones not: the same tree means
    the same content. It uses an index of its own, so what is staged does not change. None when Git cannot tell."""
    environment = without_git_variables(dict(os.environ))
    with tempfile.TemporaryDirectory() as folder:
        environment["GIT_INDEX_FILE"] = str(Path(folder) / "index")
        for command in (["git", "add", "--all"], ["git", "write-tree"]):
            completed = subprocess.run(command, cwd=root, env=environment, capture_output=True, text=True, check=False)
            if completed.returncode != 0:
                return None
    return completed.stdout.strip() or None


def verified_whole(run_all: Callable[[], int], tree: Callable[[], str | None] = content_tree,
                   record: Path = VERIFIED_PATH) -> int:
    """Runs the whole verify and records the content it approved. A failure, or a file that changed while it ran,
    leaves no record."""
    record.unlink(missing_ok=True)
    before = tree()
    result = run_all()
    if result == 0 and before is not None and tree() == before:
        record.parent.mkdir(parents=True, exist_ok=True)
        record.write_text(before + "\n", encoding="utf-8")
    return result


def already_verified(tree: Callable[[], str | None] = content_tree, record: Path = VERIFIED_PATH) -> bool:
    """Whether the last whole verify approved exactly the content of now."""
    if not record.exists():
        return False
    now = tree()
    return now is not None and record.read_text(encoding="utf-8").strip() == now


def visual_studio_path() -> Path:
    program_files = os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)")
    vswhere = Path(program_files) / "Microsoft Visual Studio" / "Installer" / "vswhere.exe"
    if not vswhere.exists():
        raise StepFailed("Visual Studio was not found. Install it with the C++ tools (docs/setup/DEV.md).")
    output = subprocess.run(
        [str(vswhere), "-latest", "-products", "*", "-requires",
         "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-property", "installationPath"],
        capture_output=True, text=True, check=False,
    ).stdout.strip()
    if not output:
        raise StepFailed("Visual Studio has no C++ tools. Install them (docs/setup/DEV.md).")
    return Path(output.splitlines()[0])


@functools.cache
def load_visual_studio_environment() -> dict[str, str]:
    """Returns the environment of a Visual Studio developer prompt. Loading it takes seconds, so it is loaded once."""
    vcvars = visual_studio_path() / "VC" / "Auxiliary" / "Build" / "vcvars64.bat"
    completed = subprocess.run(
        f'call "{vcvars}" >nul 2>&1 && set', shell=True, capture_output=True, text=True, errors="replace", check=False
    )
    if completed.returncode != 0:
        raise StepFailed("Could not load the Visual Studio environment.")
    environment = {}
    for line in completed.stdout.splitlines():
        name, separator, value = line.partition("=")
        if separator and name:
            environment[name] = value
    return environment


def build_environment() -> dict[str, str]:
    environment = dict(os.environ)
    if IS_WINDOWS and shutil.which("cl") is None:
        # The output of cmd loses the accents of a path, so the variables of the tests, such as the folder of the real
        # files, keep the value they have here.
        own = {name: value for name, value in environment.items() if name.startswith("NEXUM_")}
        environment = {**load_visual_studio_environment(), **own}
    if IS_WINDOWS:
        environment.update(MESSAGES_LANGUAGE)
    # Only the command one chooses the cases. A value left in the terminal would make the whole verify run a few cases.
    environment.pop(TEST_CASE_VARIABLE, None)
    if not environment.get("VCPKG_ROOT"):
        raise StepFailed("The VCPKG_ROOT variable is not set (docs/setup/DEV.md).")
    return environment


class Output:
    """Where the output of the commands goes. In summary mode, it is saved to a log and only its numbers are shown."""

    def __init__(self, summary: bool, log: Path | None = None) -> None:
        self.summary = summary
        self.log = log
        self.log_started = False

    def save(self, command: Sequence[str], text: str) -> None:
        if self.log is None:
            return
        self.log.parent.mkdir(parents=True, exist_ok=True)
        with self.log.open("a" if self.log_started else "w", encoding="utf-8") as log:
            log.write(f"$ {' '.join(command)}\n{text}\n")
        self.log_started = True


OUTPUT = Output(summary=False)
LOG_PATH = ROOT / "build" / "dev-last.log"

_SUMMARY_LINES = (
    re.compile(r"\d+% tests passed"),  # CTest
    re.compile(r"^\s*\d+ - \S+ \(Skipped\)"),  # CTest: a skipped test never counts as passed
    re.compile(r"^(\d+: )?\[doctest\] test cases:"),
    re.compile(r"^Ran \d+ tests? in "),  # unittest
    re.compile(r"tests: \d+ of \d+ passed"),  # the PowerShell tests of the hooks
    re.compile(r"^OK: "),  # the repository checks
    re.compile(r"^ninja: no work to do"),
)
_BUILD_PROGRESS = re.compile(r"^\[\d+/(?P<total>\d+)\]")
_WARNING = re.compile(r"\bwarning\b", re.IGNORECASE)


def summarize(text: str) -> list[str]:
    """The numbers of a command that passed: tests passed, build steps and lines with warnings."""
    lines = text.splitlines()
    summary = [line.strip() for line in lines if any(pattern.search(line) for pattern in _SUMMARY_LINES)]
    progress = [match for line in lines if (match := _BUILD_PROGRESS.match(line))]
    if progress:
        summary.append(f"compiled: {progress[-1].group('total')} build step(s)")
    warnings = sum(1 for line in lines if _WARNING.search(line))
    if warnings:
        summary.append(f"{warnings} line(s) with a warning: see {LOG_PATH.relative_to(ROOT).as_posix()}")
    return summary


def run(command: Sequence[str], environment: dict[str, str] | None = None, capture: bool = False) -> str:
    """Runs a command and returns its output. Without the summary (--full and the CI), the output goes straight to the
    screen, and the answer is empty, unless capture asks for it."""
    text = ""
    if not OUTPUT.summary and not capture:
        completed = subprocess.run(list(command), cwd=ROOT, env=environment, check=False)
    else:
        completed = subprocess.run(
            list(command), cwd=ROOT, env=environment, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            text=True, errors="replace", check=False,
        )
        text = completed.stdout or ""
        OUTPUT.save(command, text)
        if completed.returncode != 0 or not OUTPUT.summary:
            print(text, end="" if text.endswith("\n") else "\n", flush=True)
        else:
            for line in summarize(text):
                print(f"  {line}", flush=True)
    if completed.returncode != 0:
        raise StepFailed(f"Command failed with exit code {completed.returncode}: {' '.join(command)}")
    return text


def ask(command: Sequence[str], environment: dict[str, str]) -> str:
    """The answer of a command that only lists something. It is not shown."""
    completed = subprocess.run(list(command), cwd=ROOT, env=environment, capture_output=True, text=True,
                               encoding="utf-8", errors="replace", check=False)
    if completed.returncode != 0:
        raise StepFailed(f"Command failed with exit code {completed.returncode}: {' '.join(command)}\n"
                         f"{completed.stdout}{completed.stderr}")
    return completed.stdout


def run_rounds(command: Sequence[str], environment: dict[str, str], names: Sequence[str], case: str | None,
               rounds: int) -> None:
    """Runs the tests with these names, chosen by the CTest command, and stops at the first round that fails."""
    if case is not None:
        environment = {**environment, TEST_CASE_VARIABLE: doctest_filter(case)}
        command = [*command, "--verbose"]  # it shows how many cases ran
    for current in range(1, rounds + 1):
        if rounds > 1:
            print(f"  round {current} of {rounds}", flush=True)
        try:
            refuse_an_empty_run(run(command, environment, capture=True), names, case)
        except StepFailed as failure:
            if rounds == 1:
                raise
            raise StepFailed(f"Round {current} of {rounds} failed, and it was the last one to run.\n"
                             f"{failure}") from failure


def find_llvm_tool(name: str, environment: dict[str, str]) -> str:
    found = shutil.which(name, path=environment.get("PATH"))
    if found:
        return found
    if IS_WINDOWS:
        bundled = visual_studio_path() / "VC" / "Tools" / "Llvm" / "x64" / "bin" / f"{name}.exe"
        if bundled.exists():
            return str(bundled)
    raise StepFailed(f"{name} was not found (docs/setup/DEV.md).")


def cpp_files(folders: Sequence[str] = (), sources_only: bool = False) -> list[str]:
    patterns = ["*.cpp"] if sources_only else ["*.cpp", "*.hpp"]
    listed = subprocess.run(
        ["git", "ls-files", "--cached", "--others", "--exclude-standard", "--", *patterns],
        cwd=ROOT, capture_output=True, text=True, check=True, env=without_git_variables(dict(os.environ)),
    ).stdout.splitlines()
    existing = [path for path in listed if (ROOT / path).exists()]
    if not folders:
        return existing
    return [path for path in existing if path.split("/", 1)[0] in folders]


def is_test_file(path: str) -> bool:
    """The tests of each module (a Tests folder) and the shared ones (the tests folder at the root)."""
    return path.startswith("tests/") or "/Tests/" in path


def tidy_command(tool: str, build_folder: Path, path: str) -> list[str]:
    """One clang-tidy run: the rules of .clang-tidy and the compiler warnings of the Linux build, as errors, for a
    source; only the warnings for a test (P-0040)."""
    checks = TEST_CHECKS if is_test_file(path) else SOURCE_CHECKS
    return [
        tool, "--quiet", "-p", str(build_folder), f"--checks={checks}", "--extra-arg=-Wno-unused-command-line-argument",
        *(f"--extra-arg={option}" for option in LINUX_WARNINGS), path,
    ]


class Builder:
    """Configures, builds and tests one kind of build with the chosen compiler."""

    def __init__(self, compiler: str, seed: int | None = None) -> None:
        self.compiler = compiler
        self.seed = random.randrange(1, 1_000_000) if seed is None else seed
        self.configured: set[str] = set()

    def preset(self, kind: str) -> str:
        return preset_name(SYSTEM, self.compiler, kind)

    def folder(self, kind: str) -> Path:
        return ROOT / "build" / self.preset(kind)

    def configure(self, kind: str = "dev") -> None:
        # Only a configuration from zero asks the compiler again for the line of the headers. The objects stay.
        known = knows_the_headers_in_any_console(self.folder(kind))
        run(["cmake", *([] if known else ["--fresh"]), "--preset", self.preset(kind)], build_environment())
        if not knows_the_headers_in_any_console(self.folder(kind)):
            raise StepFailed("The compiler has no messages in English, and with the others a build could leave old "
                             "objects behind. Add the English language pack in the Visual Studio Installer "
                             "(docs/setup/DEV.md).")
        self.configured.add(kind)

    def configure_once(self, kind: str = "dev") -> None:
        """One command configures each kind of build only once; CMake itself notices later changes while building."""
        if kind not in self.configured:
            self.configure(kind)

    def compile(self, kind: str, environment: dict[str, str], targets: Sequence[str] = ()) -> None:
        """Compiles these targets, or everything, and refuses a folder with an object that would stay old (P-0076)."""
        command = ["cmake", "--build", "--preset", self.preset(kind)]
        run([*command, "--target", *targets] if targets else command, environment)
        folder = self.folder(kind)
        old = objects_without_headers(ask([*command, "--", "-t", "deps"], environment), folder)
        for name in old:
            (folder / name).unlink(missing_ok=True)
        if old:
            raise StepFailed("Ninja does not know the headers of these objects, so a change in a header would never "
                             "compile them again. They were removed, and the next build makes them again "
                             "(docs/setup/DEV.md):\n  " + "\n  ".join(old))

    def build(self, kind: str = "dev") -> None:
        self.configure_once(kind)
        self.compile(kind, build_environment())

    def test(self, kind: str = "dev") -> None:
        self.build(kind)
        environment = build_environment()
        seed = None
        if not in_ci() and can_draw_the_order(environment):
            seed = self.seed
            print(f"  test order: seed {seed} (the same order again: dev.py --seed {seed} {KIND_COMMANDS[kind]})",
                  flush=True)
        run(ctest_command(self.preset(kind), in_ci(), seed), environment)

    def sanitize(self) -> None:
        if not has_sanitizers(SYSTEM, self.compiler):
            print("The sanitizers do not run with this system and compiler; skipped.")
            return
        self.test("asan")

    def release(self) -> None:
        if self.compiler != "default":
            print("The player build uses the default compiler of the system; skipped.")
            return
        self.test("release")

    def listed_tests(self, kind: str, targets: Set[str], environment: dict[str, str],
                     selection: Sequence[str] = ()) -> list[ListedTest]:
        """The tests of this build, or only what CTest would run with this selection."""
        listing = ask(["ctest", "--preset", self.preset(kind), "--show-only=json-v1", *selection], environment)
        return read_tests(listing, targets)

    def one(self, name: str | None, label: str | None = None, case: str | None = None, sanitize: bool = False,
            rounds: int = 1) -> None:
        """Compiles one target and runs the tests that use its program, or runs one test of CTest or the tests with a
        label, compiling only the programs they use (P-0072)."""
        if sanitize and not has_sanitizers(SYSTEM, self.compiler):
            raise StepFailed("The sanitizers do not run with this system and compiler.")
        kind = "asan" if sanitize else "dev"
        # CMake notices by itself a change of the CMakeLists.txt files while building, so a folder that is ready is not
        # configured again: that took half of the time of one small target.
        folder = self.folder(kind)
        if not (folder / "build.ninja").exists() or not knows_the_headers_in_any_console(folder):
            self.configure(kind)
        environment = {**build_environment(), "NEXUM_FAILURES_AS_TEXT": "1"}
        targets = read_targets(
            ask(["cmake", "--build", "--preset", self.preset(kind), "--target", "help"], environment))
        if name in targets:
            self.compile(kind, environment, [name])
        tests = self.listed_tests(kind, targets, environment)
        names = chosen_tests(tests, targets, name, label)
        if not names:
            if name in targets and case is None and rounds == 1:
                print(f"  {name} was compiled, and no test uses it: nothing was tested", flush=True)
                return
            raise StepFailed(no_test_message(tests, targets, name, label))

        selection = ("--tests-regex", f"^({'|'.join(names)})$")
        # The answer has also the tests that prepare something for these ones, which CTest runs with them (fixtures).
        selected = self.listed_tests(kind, targets, environment, selection)
        others = {program for test in selected for program in test.programs} - {name}
        if others:
            self.compile(kind, environment, sorted(others))
        run_rounds([*ctest_command(self.preset(kind), in_ci()), *selection], environment, names, case, rounds)

    def tidy(self) -> None:
        environment = build_environment()
        # clang-tidy reads the headers that the build generates (the packets, cmake/NexumPacketGen.cmake), so the
        # analysis builds first. After "Build and tests" in verify, there is nothing left to build.
        self.build("dev")
        tool = find_llvm_tool("clang-tidy", environment)
        build_folder = self.folder("dev")
        files = cpp_files(TIDY_FOLDERS, sources_only=True)
        tests = sum(1 for path in files if is_test_file(path))

        def analyze(path: str) -> subprocess.CompletedProcess[str]:
            return subprocess.run(
                tidy_command(tool, build_folder, path),
                cwd=ROOT, env=environment, capture_output=True, text=True, errors="replace", check=False,
            )

        with concurrent.futures.ThreadPoolExecutor(max_workers=os.cpu_count() or 2) as pool:
            results = list(pool.map(analyze, files))

        failed = [result for result in results if result.returncode != 0]
        for result in failed:
            print(result.stdout, result.stderr, sep="\n")
        if failed:
            raise StepFailed(f"Static analysis found problems in {len(failed)} file(s).")
        print(f"Static analysis: {len(files) - tests} source file(s) and {tests} test file(s) analyzed, no problems.")


def format_code(fix: bool = False) -> None:
    environment = dict(os.environ) if not IS_WINDOWS else build_environment()
    tool = find_llvm_tool("clang-format", environment)
    files = cpp_files()
    mode = ["-i"] if fix else ["--dry-run", "--Werror"]
    for start in range(0, len(files), 40):
        run([tool, *mode, *files[start:start + 40]])


def checks(names: Sequence[str] = ("all",)) -> None:
    run([sys.executable, "scripts/checks/run.py", *names])


def pytests() -> None:
    environment = without_git_variables(dict(os.environ))
    environment["PYTHONDONTWRITEBYTECODE"] = "1"
    for folder in ("scripts/checks/tests", "tests/hooks"):
        if (ROOT / folder).is_dir():
            run([sys.executable, "-m", "unittest", "discover", "-s", folder, "-p", "test_*.py"], environment)
    if IS_WINDOWS:
        for script in sorted((ROOT / "tests" / "hooks").glob("*.tests.ps1")):
            run(["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", str(script)], environment)


def vcpkg_baseline() -> None:
    configuration = json.loads((ROOT / "vcpkg-configuration.json").read_text(encoding="utf-8"))
    print(configuration["default-registry"]["baseline"])


def run_steps(steps: Sequence[tuple[str, Callable[[], None]]]) -> int:
    finished: list[tuple[str, float]] = []
    for name, step in steps:
        print(f"\n==> {name}", flush=True)
        started = time.monotonic()
        try:
            step()
        except StepFailed as failure:
            print(f"\nFAILED: {name}\n{failure}")
            if OUTPUT.log_started and OUTPUT.log is not None:
                print(f"Full output: {OUTPUT.log.relative_to(ROOT).as_posix()}")
            return 1
        finished.append((name, time.monotonic() - started))
    print("\nResult:")
    for name, seconds in finished:
        print(f"  OK  {name} ({seconds:.1f}s)")
    if OUTPUT.log_started and OUTPUT.log is not None:
        print(f"Full output: {OUTPUT.log.relative_to(ROOT).as_posix()}")
    return 0


def quick_steps(builder: Builder, verified: bool = False) -> list[tuple[str, Callable[[], None]]]:
    """All of them are also steps of verify. After a verify of exactly this content, only the fast checks run again."""
    if verified:
        return [("Repository checks", checks)]
    return [
        ("Formatting", format_code),
        ("Build and tests", builder.test),
        ("Repository checks", checks),
        ("Tests of the checks and hooks", pytests),
    ]


def build_only_steps(builder: Builder) -> list[tuple[str, Callable[[], None]]]:
    """What the CI runs on every system. Formatting, static analysis and the player build have jobs of their own."""
    return [
        ("Build and tests", builder.test),
        ("Build and tests with sanitizers", builder.sanitize),
        ("Repository checks", checks),
        ("Tests of the checks and hooks", pytests),
    ]


def verify_steps(builder: Builder) -> list[tuple[str, Callable[[], None]]]:
    return [
        ("Formatting", format_code),
        ("Build and tests", builder.test),
        ("Build and tests with sanitizers", builder.sanitize),
        ("Player build and tests", builder.release),
        ("Static analysis", builder.tidy),
        ("Repository checks", checks),
        ("Tests of the checks and hooks", pytests),
    ]


class BuildMark:
    """The mark of the command that is using the build folder. A second one stops with the name of the first, instead of
    compiling beside it, which would spoil both (P-0075). The system keeps the mark for this process and takes it back
    when the process ends, also by a crash, so what a process that is gone left in the file stops nobody."""

    def __init__(self, command: str) -> None:
        self.command = command

    def __enter__(self) -> None:
        path = ROOT / "build" / "in-use.txt"
        path.parent.mkdir(parents=True, exist_ok=True)
        self.file = path.open("a+b")
        if not self.take():
            self.file.seek(0)
            user = self.file.read().decode(errors="replace") or "another command"
            self.file.close()
            raise StepFailed(f"The build folder is in use: {user}. Two commands there at the same time would spoil each "
                             "other, so this one stopped before it touched anything. Wait for the other to end, and run "
                             "this one again (docs/setup/DEV.md).")
        self.file.truncate(0)
        self.file.write(f"dev.py {self.command}, process {os.getpid()}, since {time.strftime('%H:%M:%S')}".encode())
        self.file.flush()

    def __exit__(self, *failure: object) -> None:
        self.file.truncate(0)
        self.file.close()

    def take(self) -> bool:
        """Whether nobody else has the mark. Each system has only its own module for this."""
        try:
            if IS_WINDOWS:
                import msvcrt
                # Nobody else can read a byte that is taken, so this one is far after the text.
                self.file.seek(1 << 20)
                msvcrt.locking(self.file.fileno(), msvcrt.LK_NBLCK, 1)
            else:
                import fcntl
                fcntl.flock(self.file, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except (BlockingIOError, PermissionError):
            return False
        return True


# The commands that do not use the build folder. Every other one, also one that is new, takes its mark.
WITHOUT_THE_BUILD_FOLDER = ("format", "checks", "pytests", "vcpkg-baseline")


def main(arguments: Sequence[str]) -> int:
    parser = argparse.ArgumentParser(description="Builds and verifies the Nexum.")
    parser.add_argument("command", choices=[
        "verify", "quick", "configure", "build", "test", "sanitize", "release", "one", "format", "tidy", "checks",
        "pytests", "vcpkg-baseline",
    ])
    parser.add_argument("--compiler", choices=["default", "gcc"], default="default",
                        help="gcc: use GCC instead of Clang (Linux only)")
    parser.add_argument("--fix", action="store_true", help="format: correct the files")
    parser.add_argument("--no-static", action="store_true", help="verify: skip formatting, analysis and release")
    parser.add_argument("--full", action="store_true", help="show the whole output of every command, as in the CI")
    parser.add_argument("--seed", type=int, help="the order of the tests, to repeat the one of a run that failed")
    parser.add_argument("--case", metavar="TEXT", help="one: only the cases of doctest with this text in their name")
    parser.add_argument("--sanitize", action="store_true", help="one: use the build with the memory sanitizers")
    parser.add_argument("--repeat", type=int, metavar="N", help="one: run N times, and stop at the first failure")
    parser.add_argument("--label", metavar="NAME", help="one: the tests with this label, in place of a target")
    parser.add_argument("names", nargs="*", help="checks: which checks to run; one: the target or the test")
    options = parser.parse_intermixed_args(arguments)
    if options.command == "one":
        if len(options.names) + (options.label is not None) != 1:
            parser.error("one takes one target or one test, or --label in place of it")
        if options.repeat is not None and options.repeat < 1:
            parser.error("--repeat takes a number from 1 up")
    elif options.case is not None or options.sanitize or options.repeat is not None or options.label is not None:
        parser.error("--case, --sanitize, --repeat and --label are options of the command one")
    builder = Builder(options.compiler, options.seed)
    if not options.full and not os.environ.get("CI"):
        OUTPUT.summary = True
        OUTPUT.log = LOG_PATH

    if options.command in WITHOUT_THE_BUILD_FOLDER:
        return run_command(options, builder)
    try:
        with BuildMark(options.command):
            return run_command(options, builder)
    except StepFailed as refused:
        print(f"\nFAILED: {options.command}\n{refused}")
        return 1


def run_command(options: argparse.Namespace, builder: Builder) -> int:
    simple: dict[str, Callable[[], None]] = {
        "configure": builder.configure, "build": builder.build, "test": builder.test, "sanitize": builder.sanitize,
        "release": builder.release, "tidy": builder.tidy, "pytests": pytests,
    }
    if options.command == "verify":
        if options.no_static:
            return run_steps(build_only_steps(builder))
        if in_ci() or options.compiler != "default":
            return run_steps(verify_steps(builder))
        return verified_whole(lambda: run_steps(verify_steps(builder)))
    if options.command == "quick":
        verified = not in_ci() and options.compiler == "default" and already_verified()
        if verified:
            print("The last verify approved exactly this content: only the repository checks run again.")
        return run_steps(quick_steps(builder, verified))
    if options.command == "one":
        name = options.names[0] if options.names else None
        return run_steps([(f"one {name or f'--label {options.label}'}", lambda: builder.one(
            name, options.label, options.case, options.sanitize, options.repeat or 1))])
    if options.command == "vcpkg-baseline":
        vcpkg_baseline()
        return 0
    if options.command == "format":
        return run_steps([("Formatting", lambda: format_code(options.fix))])
    if options.command == "checks":
        return run_steps([("Repository checks", lambda: checks(options.names or ("all",)))])
    return run_steps([(options.command, simple[options.command])])


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
