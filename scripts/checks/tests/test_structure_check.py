import shutil
import unittest

from support import TempRepositoryTest

from nexum_checks import structure_check

CORE = "Engine/Core"
GAME = "Games/MuOnline"
TOOL = "Games/MuOnline/Tools/MuImport"
ROOT_TOOL = "Tools/Importer"


class StructureCheckTests(TempRepositoryTest):
    def setUp(self) -> None:
        super().setUp()
        for required in structure_check.REQUIRED_FILES:
            self.write(required, "")
        self.write("vcpkg.json", '{"dependencies": ["doctest", {"name": "sdl3"}]}')
        self.write(structure_check.THIRD_PARTY_FILE, "| `doctest` | MIT | tests |\n| `sdl3` | zlib | window |\n")
        self.write("CMakeLists.txt", f"add_subdirectory({CORE})\n")
        self.module(CORE, "Nexum/Core", "Version")

    def module(self, where: str, headers: str, name: str) -> None:
        self.write(f"{where}/CMakeLists.txt", "add_subdirectory(Tests)\n")
        self.write(f"{where}/Private/{name}.cpp", "")
        self.write(f"{where}/Public/{headers}/{name}.hpp", "")
        self.write(f"{where}/Tests/{name}Test.cpp", "")

    def add_to_build(self, *modules: str, tools: tuple[str, ...] = ()) -> None:
        text = "".join(f"add_subdirectory({module})\n" for module in (CORE, *modules))
        if tools:
            text += "if(NEXUM_AUTHORING)\n" + "".join(f"    add_subdirectory({tool})\n" for tool in tools) + "endif()\n"
        self.write("CMakeLists.txt", text)

    def game_tool(self, where: str = TOOL, headers: str = "MuImport") -> None:
        self.module(GAME, "Mu", "ModuleIdentity")
        self.write(f"{where}/CMakeLists.txt", "add_subdirectory(Tests)\n")
        self.write(f"{where}/Private/App/Main.cpp", "")
        self.write(f"{where}/Public/{headers}/Formats/ModelFile.hpp", "")
        self.write(f"{where}/Tests/ModelFileTest.cpp", "")

    def test_a_valid_repository_has_no_findings(self) -> None:
        self.assertEqual(structure_check.run(self.root), [])

    def test_a_missing_required_file_is_refused(self) -> None:
        for required in ("docs/VISION.md", structure_check.REFERENCE_SPEC, "docs/referencia/README.md"):
            with self.subTest(required=required):
                (self.root / required).unlink()
                self.assert_refused(structure_check.run(self.root), required)
                self.write(required, "")

    def test_the_visual_guide_the_license_list_and_the_reference_spec_are_required(self) -> None:
        for required in ("docs/VISUAL.md", "docs/THIRD_PARTY.md", structure_check.REFERENCE_SPEC):
            with self.subTest(required=required):
                self.assertIn(required, structure_check.REQUIRED_FILES)

    def test_a_library_without_a_registered_license_is_refused(self) -> None:
        self.write(structure_check.THIRD_PARTY_FILE, "| `doctest` | MIT | tests |\n")
        self.assert_refused(structure_check.run(self.root), "the library 'sdl3' has no license registered")

    def test_a_library_with_an_empty_license_is_refused(self) -> None:
        self.write(structure_check.THIRD_PARTY_FILE, "| `doctest` | MIT | tests |\n| `sdl3` |  | window |\n")
        self.assert_refused(structure_check.run(self.root), "the library 'sdl3' has no license registered")

    def test_a_library_that_left_the_build_must_leave_the_list(self) -> None:
        self.write("vcpkg.json", '{"dependencies": ["doctest"]}')
        self.assert_refused(structure_check.run(self.root), "the library 'sdl3' is registered but is not in vcpkg.json")

    def test_planned_libraries_written_without_backticks_are_not_registrations(self) -> None:
        self.write(structure_check.THIRD_PARTY_FILE,
                   "| `doctest` | MIT | tests |\n| `sdl3` | zlib | window |\n\n- EnTT (MIT): later.\n")
        self.assertEqual(structure_check.run(self.root), [])

    def test_an_invalid_library_manifest_is_refused(self) -> None:
        self.write("vcpkg.json", "{")
        self.assert_refused(structure_check.run(self.root), "not valid JSON")

    def test_a_module_must_be_named_in_pascal_case(self) -> None:
        self.write("Engine/nexum_physics/CMakeLists.txt", "")
        self.assert_refused(structure_check.run(self.root), "modules must be named")

    def test_the_kit_keeps_its_headers_below_the_nexum_folder(self) -> None:
        self.module("Kit/GridRpg", "Nexum/GridRpg", "KitIdentity")
        self.add_to_build("Kit/GridRpg")
        self.assertEqual(structure_check.run(self.root), [])

    def test_the_kit_follows_the_same_module_rules(self) -> None:
        self.write("Kit/GridRpg/CMakeLists.txt", "")
        findings = structure_check.run(self.root)
        self.assert_refused(findings, "needs a Private folder")
        self.assert_refused(findings, "Public/Nexum/GridRpg")
        self.assert_refused(findings, "needs tests")

    def test_the_game_module_keeps_its_headers_in_the_mu_folder(self) -> None:
        self.module("Games/MuOnline", "Mu", "ModuleIdentity")
        self.add_to_build("Games/MuOnline")
        self.assertEqual(structure_check.run(self.root), [])

    def test_the_game_module_cannot_use_another_header_folder(self) -> None:
        self.module("Games/MuOnline", "MuOnline", "ModuleIdentity")
        self.add_to_build("Games/MuOnline")
        self.assert_refused(structure_check.run(self.root), "Public/Mu")

    def test_a_tool_needs_private_code_and_tests_but_no_public_headers(self) -> None:
        self.write(f"{ROOT_TOOL}/CMakeLists.txt", "add_subdirectory(Tests)\n")
        self.write(f"{ROOT_TOOL}/Private/Main.cpp", "")
        self.write(f"{ROOT_TOOL}/Tests/ImporterTest.cpp", "")
        self.add_to_build(tools=(ROOT_TOOL,))
        self.assertEqual(structure_check.run(self.root), [])

    def test_a_tool_without_tests_is_refused(self) -> None:
        self.write(f"{ROOT_TOOL}/CMakeLists.txt", "")
        self.write(f"{ROOT_TOOL}/Private/Main.cpp", "")
        self.add_to_build(tools=(ROOT_TOOL,))
        self.assert_refused(structure_check.run(self.root), "needs tests")

    def test_a_tool_of_a_game_follows_the_layout_of_the_modules(self) -> None:
        """[0003-CA-01] Games/<Game>/Tools/<Tool>: Private, Public/<Tool>, tests and the entry in the build."""
        self.game_tool()
        self.add_to_build(GAME, tools=(TOOL,))
        self.assertEqual(structure_check.run(self.root), [])

    def test_a_tool_of_a_game_with_a_wrong_layout_is_refused(self) -> None:
        """[0003-CA-01] Each part of the layout is checked, with the exact reason."""
        cases = (
            (lambda: shutil.rmtree(self.root / f"{TOOL}/Public"), "public headers must live in Public/MuImport"),
            (lambda: shutil.rmtree(self.root / f"{TOOL}/Private"), "the module needs a Private folder"),
            (lambda: shutil.rmtree(self.root / f"{TOOL}/Tests"), "the module needs tests in its Tests folder"),
            (lambda: (self.root / f"{TOOL}/CMakeLists.txt").unlink(), "the module needs a CMakeLists.txt"),
            (lambda: self.add_to_build(GAME), "the module is not added to the top-level CMakeLists.txt"),
        )
        for damage, reason in cases:
            with self.subTest(reason=reason):
                self.game_tool()
                self.add_to_build(GAME, tools=(TOOL,))
                damage()
                self.assertIn(f"[structure] {TOOL}: {reason}", self.messages(structure_check.run(self.root)))
                shutil.rmtree(self.root / TOOL)

    def test_a_tool_of_a_game_named_against_the_rules_is_refused(self) -> None:
        """[0003-CA-01] The name of a tool of a game is PascalCase, like every module."""
        self.game_tool("Games/MuOnline/Tools/mu_import", "mu_import")
        self.add_to_build(GAME, tools=("Games/MuOnline/Tools/mu_import",))
        self.assertEqual(self.message_list(structure_check.run(self.root)),
                         ["[structure] Games/MuOnline/Tools/mu_import: modules must be named in PascalCase"])

    def test_the_headers_of_a_tool_of_a_game_live_in_a_folder_named_after_it(self) -> None:
        """[0003-CA-01] Public/<Tool>/, as in the ADR 0022."""
        self.game_tool(headers="Mu")
        self.add_to_build(GAME, tools=(TOOL,))
        self.assertEqual(self.message_list(structure_check.run(self.root)),
                         [f"[structure] {TOOL}: public headers must live in Public/MuImport"])

    def test_folders_that_only_resemble_the_tools_of_a_game_are_part_of_the_game(self) -> None:
        """[0003-CA-01] Games/<Game>/Private/Tools/ is a folder of the game, not a tool to check."""
        self.module(GAME, "Mu", "ModuleIdentity")
        self.write(f"{GAME}/Private/Tools/Helper.cpp", "")
        self.add_to_build(GAME)
        self.assertEqual(structure_check.run(self.root), [])

    def test_every_tool_enters_the_build_only_inside_the_authoring_block(self) -> None:
        """[0003-CA-01] No tool of either folder enters the player build (INV-02, ADR 0043)."""
        self.game_tool()
        self.write(f"{ROOT_TOOL}/CMakeLists.txt", "add_subdirectory(Tests)\n")
        self.write(f"{ROOT_TOOL}/Private/Main.cpp", "")
        self.write(f"{ROOT_TOOL}/Tests/ImporterTest.cpp", "")
        accepted = (
            f"if(NEXUM_AUTHORING)\n  add_subdirectory({ROOT_TOOL})\n  add_subdirectory({TOOL})\nendif()\n",
            f"IF( NEXUM_AUTHORING )\n  if(WIN32)\n    add_subdirectory( {ROOT_TOOL} )\n  endif()\n"
            f'  add_subdirectory("{TOOL}")\nendif()\n',
            f"if(NEXUM_AUTHORING) # the tools\n  add_subdirectory({ROOT_TOOL})\nendif()\n"
            f"if(NEXUM_AUTHORING)\n  add_subdirectory({TOOL})\nendif()\n",
        )
        for block in accepted:
            with self.subTest(block=block):
                self.write("CMakeLists.txt", f"add_subdirectory({CORE})\nadd_subdirectory({GAME})\n{block}")
                self.assertEqual(structure_check.run(self.root), [])
        refused = (
            f"add_subdirectory({TOOL})\nif(NEXUM_AUTHORING)\n  add_subdirectory({ROOT_TOOL})\nendif()\n",
            f"if(NEXUM_AUTHORING)\n  add_subdirectory({ROOT_TOOL})\nendif()\nadd_subdirectory({TOOL})\n",
            f"if(NEXUM_AUTHORING)\n  add_subdirectory({ROOT_TOOL})\nelse()\n  add_subdirectory({TOOL})\nendif()\n",
            f"if(NOT NEXUM_AUTHORING)\n  add_subdirectory({TOOL})\nendif()\n"
            f"if(NEXUM_AUTHORING)\n  add_subdirectory({ROOT_TOOL})\nendif()\n",
            f"if(WIN32)\n  add_subdirectory({TOOL})\nendif()\nif(NEXUM_AUTHORING)\n  add_subdirectory({ROOT_TOOL})\nendif()\n",
            f"if(NEXUM_AUTHORING)\n  add_subdirectory({ROOT_TOOL})\n  add_subdirectory({TOOL})\nendif()\n"
            f"add_subdirectory({TOOL})\n",
            f"if(NEXUM_AUTHORING)\n  add_subdirectory({ROOT_TOOL})\nelseif(WIN32)\n  add_subdirectory({TOOL})\nendif()\n",
        )
        for block in refused:
            with self.subTest(block=block):
                self.write("CMakeLists.txt", f"add_subdirectory({CORE})\nadd_subdirectory({GAME})\n{block}")
                self.assertEqual(self.message_list(structure_check.run(self.root)),
                                 [f"[structure] {TOOL}: the tool enters the build outside the if(NEXUM_AUTHORING) "
                                  "block: no tool enters the player build (INV-02)"])
        self.write("CMakeLists.txt",
                   f"add_subdirectory({CORE})\nadd_subdirectory({GAME})\nadd_subdirectory({ROOT_TOOL})\n"
                   f"if(NEXUM_AUTHORING)\n  add_subdirectory({TOOL})\nendif()\n")
        self.assertEqual(self.message_list(structure_check.run(self.root)),
                         [f"[structure] {ROOT_TOOL}: the tool enters the build outside the if(NEXUM_AUTHORING) "
                          "block: no tool enters the player build (INV-02)"])

    def message_list(self, findings: list) -> list[str]:
        return [str(finding) for finding in findings]

    def test_a_module_must_be_added_to_the_build(self) -> None:
        self.write("CMakeLists.txt", "")
        self.assert_refused(structure_check.run(self.root), "not added to the top-level")

    def test_a_module_needs_a_private_folder(self) -> None:
        shutil.rmtree(self.root / f"{CORE}/Private")
        self.assert_refused(structure_check.run(self.root), "needs a Private folder")

    def test_a_module_needs_public_headers_in_the_right_folder(self) -> None:
        shutil.rmtree(self.root / f"{CORE}/Public")
        self.assert_refused(structure_check.run(self.root), "Public/Nexum/Core")

    def test_public_folders_written_with_the_wrong_case_are_refused(self) -> None:
        shutil.rmtree(self.root / f"{CORE}/Public")
        self.write(f"{CORE}/Public/nexum/core/Version.hpp", "")
        self.assert_refused(structure_check.run(self.root), "Public/Nexum/Core")

    def test_a_module_needs_tests(self) -> None:
        shutil.rmtree(self.root / f"{CORE}/Tests")
        self.assert_refused(structure_check.run(self.root), "needs tests")

    def test_an_empty_tests_folder_is_not_enough(self) -> None:
        (self.root / f"{CORE}/Tests/VersionTest.cpp").unlink()
        self.assert_refused(structure_check.run(self.root), "needs tests")

    def test_the_tests_of_a_module_must_be_added_to_its_build(self) -> None:
        self.write(f"{CORE}/CMakeLists.txt", "")
        self.assert_refused(structure_check.run(self.root), "not added to the build of the module")

    def test_unused_folders_cannot_appear(self) -> None:
        for folder in ("src", "include", "source", "tools"):
            with self.subTest(folder=folder):
                self.write(f"{folder}/A.cpp", "")
                self.assert_refused(structure_check.run(self.root), "this folder is not used")
                shutil.rmtree(self.root / folder)

    def test_the_tools_folder_of_the_spec_is_not_confused_with_the_lower_case_one(self) -> None:
        self.write("Tools/README.md", "")
        self.assertEqual(structure_check.run(self.root), [])

    def test_cpp_files_must_be_pascal_case(self) -> None:
        for name in ("tick_clock.cpp", "tickClock.hpp", "Tick_Clock.cpp"):
            with self.subTest(name=name):
                self.write(f"{CORE}/Private/{name}", "")
                self.assert_refused(structure_check.run(self.root), "PascalCase")
                (self.root / f"{CORE}/Private/{name}").unlink()

    def test_the_rule_also_applies_to_the_tests_of_the_repository(self) -> None:
        self.write("tests/architecture/use_after_free.cpp", "")
        self.assert_refused(structure_check.run(self.root), "PascalCase")

    def test_test_files_must_end_with_test(self) -> None:
        self.write(f"{CORE}/Tests/Version.cpp", "")
        self.assert_refused(structure_check.run(self.root), "Test.cpp")

    def test_files_of_the_original_game_are_refused_anywhere(self) -> None:
        for path in ("Content/Player.bmd", "Content/Grass.OZJ", "docs/sample.ozt", f"{TOOL}/Tests/Light.ozb",
                     "Content/World1/EncTerrain1.att", "Content/World1/EncTerrain1.map", "Content/terrain1.att",
                     "Content/TerrainHeight.OZB"):
            with self.subTest(path=path):
                self.write(path, "")
                self.assert_refused(structure_check.run(self.root), "never enter the repository (INV-17)")
                (self.root / path).unlink()

    def test_own_content_with_ordinary_names_is_allowed(self) -> None:
        for path in ("Content/Meshes/Cube.glb", "Content/Textures/Checker.ktx2", "Content/Maps/Small.json"):
            self.write(path, "")
        self.assertEqual(structure_check.run(self.root), [])


if __name__ == "__main__":
    unittest.main()
