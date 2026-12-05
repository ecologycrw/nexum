import unittest
from pathlib import Path

import support  # noqa: F401

from nexum_checks.cli import CHECKS
from nexum_checks.repository import is_game_tool

ROOT = Path(__file__).resolve().parents[3]


class RepositoryTests(unittest.TestCase):
    def test_this_repository_passes_every_check(self) -> None:
        findings = [str(finding) for name, check in CHECKS.items() for finding in check(ROOT)]
        self.assertEqual(findings, [])


class GameToolTests(unittest.TestCase):
    def test_a_path_inside_the_tools_of_a_game_is_a_game_tool(self) -> None:
        """[0003-CA-01] Games/<Game>/Tools/ holds the tools of each game (ADR 0043)."""
        for where in ("Games/MuOnline/Tools/MuImport/Private/Formats/Model/A.cpp",
                      "Games/MuOnline/Tools/MuImport/CMakeLists.txt", "Games/OtherGame/Tools/Packer/Tests/ATest.cpp",
                      "Games/MuOnline/Tools/README.md"):
            with self.subTest(where=where):
                self.assertTrue(is_game_tool(where))

    def test_only_that_exact_folder_is_a_game_tool(self) -> None:
        """[0003-CA-01] The parts of the path are compared: a shell pattern would also take Private/Tools/."""
        for where in ("Games/MuOnline/Private/Tools/A.cpp", "Games/MuOnline/Private/Tools/MuImport/A.cpp",
                      "Games/MuOnline/App/Tools/A.cpp", "Games/MuOnline/tools/MuImport/A.cpp",
                      "Games/MuOnline/ToolsExtra/A.cpp", "Games/MuOnline/MyTools/A.cpp", "Games/Tools/A.cpp",
                      "Games/MuOnline/Tools", "Games//Tools/A.cpp", "Games/MuOnline/A.cpp", "Tools/MuImport/A.cpp",
                      "Engine/Core/Tools/A.cpp", "Kit/GridRpg/Tools/A.cpp", "tests/Games/MuOnline/Tools/A.cpp",
                      "games/MuOnline/Tools/A.cpp"):
            with self.subTest(where=where):
                self.assertFalse(is_game_tool(where))


if __name__ == "__main__":
    unittest.main()
