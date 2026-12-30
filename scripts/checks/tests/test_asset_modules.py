"""What a program that only reads the formats of the cache brings with it (CA-09 of slice 10, ADR 0059).

Engine/Assets, with the formats and the VFS, links only the core. What opens a file, runs on a worker or talks to the
GPU is Engine/AssetLoading, above it. A library that is linked brings the ones that it links, also the private ones,
so the links are followed to the end, through the CMake files of the whole repository.
"""

import re
import unittest
from pathlib import Path

from support import TempRepositoryTest

from nexum_checks import cmake_language
from nexum_checks.repository import iter_files, read_text

ROOT = Path(__file__).resolve().parents[3]
FORMATS = "Nexum::Assets"
LOADING = "Nexum::AssetLoading"
FUZZ_TARGETS = "Engine/Assets/Tests/CMakeLists.txt"

# The GPU, the window and the files of the system, SDL, the workers and their threads, and the module that uses them.
HEAVY = re.compile(r"(nexum_|Nexum::)(render|platform|jobs|asset_?loading)|SDL|Threads::", re.IGNORECASE)
# The words of a declaration before a list, and the lists that hold links.
_WORDS = frozenset({"ALIAS", "SOURCES", "SEEDS", "LABELS", "PUBLIC_DEPS", "PRIVATE_DEPS", "DEPS", "PUBLIC", "PRIVATE",
                    "INTERFACE", "LINK_PUBLIC", "LINK_PRIVATE", "LINK_INTERFACE_LIBRARIES"})
_LINKS = {"nexum_add_library": {"PUBLIC_DEPS", "PRIVATE_DEPS"}, "nexum_add_program": {"DEPS"},
          "nexum_add_tests": {"DEPS"}, "nexum_add_fuzz_target": {"DEPS"},
          "target_link_libraries": _WORDS | {""}}
# The main function that the function of the build adds to each of these programs (cmake/).
_MAIN = {"nexum_add_tests": "nexum_test_main", "nexum_add_fuzz_target": "nexum_fuzz_seed_main"}
_PLAIN_NAME = re.compile(r"[A-Za-z0-9_:.+-]+")


def links_of(root: Path) -> dict[str, set[str]]:
    """The names that each target links, as its CMake files write them. An alias links the target it stands for."""
    links: dict[str, set[str]] = {}
    for file in iter_files(root, "CMakeLists.txt", ".cmake"):
        for command in cmake_language.commands(read_text(file)):
            _add_links(command, links)
    return links


def _add_links(command: cmake_language.Command, links: dict[str, set[str]]) -> None:
    words = [argument.text for argument in command.arguments]
    if command.name == "add_library" and words[1:2] == ["ALIAS"]:
        links.setdefault(words[0], set()).add(words[2])
    elif command.name in _LINKS:
        found = links.setdefault(words[0], set())
        if command.name in _MAIN:
            found.add(_MAIN[command.name])
        before = ""
        for word in words[1:]:
            if word in _WORDS:
                before = word
            elif before == "ALIAS":
                links.setdefault(word, set()).add(words[0])
            elif before in _LINKS[command.name]:
                found.add(word)


def brought_by(target: str, links: dict[str, set[str]]) -> set[str]:
    """Every name that comes with the target. A name that is not written in full, such as ${name}, is not followed,
    and could hide anything: it is refused."""
    found: set[str] = set()
    waiting = [target]
    while waiting:
        for name in links.get(waiting.pop(), set()) - found:
            if not _PLAIN_NAME.fullmatch(name):
                raise ValueError(f"the link {name} is not written in full")
            found.add(name)
            waiting.append(name)
    return found


def heavy_of(target: str, links: dict[str, set[str]]) -> list[str]:
    return sorted(name for name in brought_by(target, links) if HEAVY.match(name))


class AssetModulesTests(unittest.TestCase):
    links: dict[str, set[str]]

    @classmethod
    def setUpClass(cls) -> None:
        cls.links = links_of(ROOT)

    def test_the_formats_link_only_the_core(self) -> None:
        """[0010-CA-09] The GPU, the files and the workers left Engine/Assets with the loading."""
        self.assertEqual(self.links[FORMATS], {"nexum_assets"})
        self.assertEqual(self.links["nexum_assets"], {"Nexum::Core"})

    def test_a_program_that_only_reads_a_format_brings_no_gpu_no_sdl_and_no_worker(self) -> None:
        """[0010-CA-09] Each fuzz target of the formats is such a program. The loading shows that a link is seen."""
        for name in ("Nexum::Render", "Nexum::Platform", "SDL3::SDL3", "Nexum::Jobs", "Threads::Threads"):
            self.assertIn(name, heavy_of(LOADING, self.links))
        programs = [command.arguments[0].text for command in cmake_language.commands(read_text(ROOT / FUZZ_TARGETS))
                    if command.name == "nexum_add_fuzz_target"]
        self.assertIn("nexum_assets_model", programs)
        for program in programs:
            with self.subTest(program=program):
                self.assertLessEqual({"nexum_core", "nexum_test_failures"}, brought_by(program, self.links))
                self.assertEqual(heavy_of(program, self.links), [])


class LinkReadingTests(TempRepositoryTest):
    """The reading of the links, in small repositories: where it looked away, the tests above would pass alone."""

    CORE = "nexum_add_library(nexum_core\n    ALIAS Nexum::Core\n    SOURCES A.cpp\n    PRIVATE_DEPS yyjson::yyjson)\n"
    RENDER = ("nexum_add_library(nexum_render ALIAS Nexum::Render SOURCES R.cpp PUBLIC_DEPS Nexum::Core\n"
              "    PRIVATE_DEPS SDL3::SDL3)\n")

    def heavy(self, assets: str, more: str = "") -> list[str]:
        self.write("Engine/Core/CMakeLists.txt", self.CORE)
        self.write("Engine/Render/CMakeLists.txt", self.RENDER + more)
        self.write("Engine/Assets/CMakeLists.txt", assets)
        return heavy_of(FORMATS, links_of(self.root))

    @staticmethod
    def assets(links: str) -> str:
        return f"nexum_add_library(nexum_assets\n    ALIAS Nexum::Assets\n    SOURCES Private/Render.cpp\n    {links})\n"

    def test_a_link_that_comes_back_is_seen_wherever_it_is_written(self) -> None:
        """[0010-CA-09] Straight, private, through another target, in a later command and by the name of the target."""
        plain = self.assets("PUBLIC_DEPS Nexum::Core")
        between = "nexum_add_library(nexum_time ALIAS Nexum::Time SOURCES T.cpp PRIVATE_DEPS Nexum::Render)\n"
        both = ["Nexum::Render", "SDL3::SDL3", "nexum_render"]
        self.assertEqual(self.heavy(plain), [])
        self.assertEqual(self.heavy(self.assets("PUBLIC_DEPS Nexum::Core Nexum::Render")), both)
        self.assertEqual(self.heavy(self.assets("PUBLIC_DEPS Nexum::Core\n    PRIVATE_DEPS Nexum::Render")), both)
        self.assertEqual(self.heavy(self.assets("PUBLIC_DEPS Nexum::Core Nexum::Time"), between), both)
        self.assertEqual(self.heavy(plain + "target_link_libraries(nexum_assets PRIVATE Nexum::Render)\n"), both)
        self.assertEqual(self.heavy(plain + "target_link_libraries(nexum_assets nexum_render)\n"),
                         ["SDL3::SDL3", "nexum_render"])
        self.assertEqual(self.heavy(plain + "# target_link_libraries(nexum_assets PRIVATE Nexum::Render)\n"), [])

    def test_a_link_that_is_not_written_in_full_is_refused(self) -> None:
        with self.assertRaisesRegex(ValueError, r"the link \$\{extra\} is not written in full"):
            self.heavy(self.assets("PUBLIC_DEPS Nexum::Core ${extra}"))


if __name__ == "__main__":
    unittest.main()
