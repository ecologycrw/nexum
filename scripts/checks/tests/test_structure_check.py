import shutil
import unittest

from support import TempRepositoryTest

from nexum_checks import structure_check

CORE = "Engine/Core"
AUTHORING = "Engine/Authoring"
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

    def with_features(self, features: str, registry: str = "") -> None:
        self.write("vcpkg.json", f'{{"dependencies": ["doctest", {{"name": "sdl3"}}], "features": {features}}}')
        self.write(structure_check.THIRD_PARTY_FILE,
                   f"| `doctest` | MIT | tests |\n| `sdl3` | zlib | window |\n{registry}")

    def test_the_libraries_of_a_feature_with_a_registered_license_are_accepted(self) -> None:
        """[0004-CA-03] Written as a name or as an object, with or without a platform (P-0005)."""
        self.with_features(
            '{"profiler": {"description": "p", "dependencies": '
            '[{"name": "tracy", "default-features": false, "features": ["on-demand"]}]},'
            ' "shader-tools": {"description": "s", "dependencies": '
            '["spirv-cross", {"name": "directx-dxc", "platform": "windows | (linux & x64)"}]},'
            ' "empty": {"description": "e"}}',
            "\n| `tracy` | BSD-3-Clause | profiler |\n| `spirv-cross` | Apache-2.0 | shaders |\n"
            "| `directx-dxc` | NCSA | shaders |\n")
        self.assertEqual(structure_check.run(self.root), [])

    def test_a_library_of_a_feature_without_a_registered_license_is_refused(self) -> None:
        """[0004-CA-03] The refusal names the feature that brings the library (P-0005)."""
        refusal = [f"[structure] {structure_check.THIRD_PARTY_FILE}: "
                   "the library 'tracy' of the feature 'profiler' has no license registered"]
        features = '{"profiler": {"description": "p", "dependencies": [{"name": "tracy"}]}}'
        for registry in ("", "| `tracy` |  | profiler |\n", "- **Tracy 0.15.0** (BSD-3-Clause): the profiler.\n"):
            with self.subTest(registry=registry):
                self.with_features(features, registry)
                self.assertEqual(self.message_list(structure_check.run(self.root)), refusal)

    def test_a_registered_library_must_be_in_the_dependencies_or_in_a_feature(self) -> None:
        """[0004-CA-03] A registration left behind when its feature leaves vcpkg.json (P-0005)."""
        refusal = [f"[structure] {structure_check.THIRD_PARTY_FILE}: the library 'tracy' is registered but is not "
                   "in vcpkg.json, neither in the dependencies nor in a feature"]
        for features in ("{}", '{"profiler": {"description": "p"}}',
                         '{"profiler": {"description": "p", "dependencies": ["doctest"]}}'):
            with self.subTest(features=features):
                self.with_features(features, "| `tracy` | BSD-3-Clause | profiler |\n")
                self.assertEqual(self.message_list(structure_check.run(self.root)), refusal)

    def test_the_features_of_a_library_are_not_libraries(self) -> None:
        """[0004-CA-03] Only the features of vcpkg.json bring libraries, not the features asked of a library."""
        self.write("vcpkg.json", '{"dependencies": ["doctest", {"name": "sdl3", "default-features": false, '
                                 '"features": ["vulkan", {"name": "x11", "platform": "linux"}]}], '
                                 '"features": {"profiler": {"description": "p", "dependencies": '
                                 '[{"name": "tracy", "features": ["on-demand"]}]}}}')
        self.write(structure_check.THIRD_PARTY_FILE,
                   "| `doctest` | MIT | tests |\n| `sdl3` | zlib | window |\n| `tracy` | BSD-3-Clause | profiler |\n")
        self.assertEqual(structure_check.run(self.root), [])

    def test_a_library_in_the_dependencies_and_in_a_feature_is_refused_once(self) -> None:
        """[0004-CA-03] The main dependencies name the library first."""
        self.write("vcpkg.json", '{"dependencies": ["doctest", "sdl3", "glm"], '
                                 '"features": {"tools": {"description": "t", "dependencies": ["glm"]}}}')
        refusal = f"[structure] {structure_check.THIRD_PARTY_FILE}: the library 'glm' has no license registered"
        self.assertEqual(self.message_list(structure_check.run(self.root)), [refusal])

    def test_a_manifest_in_a_form_vcpkg_does_not_read_is_refused(self) -> None:
        """[0004-CA-03] A library hidden by a wrong form would never be compared with the list."""
        refusal = ["[structure] vcpkg.json: the dependencies and the features are not in the form vcpkg reads"]
        for manifest in ('["doctest"]', '{"dependencies": "doctest"}', '{"dependencies": [{"version>=": "1"}]}',
                         '{"dependencies": ["doctest", 7]}', '{"dependencies": [""]}',
                         '{"dependencies": ["doctest"], "features": ["profiler"]}',
                         '{"dependencies": ["doctest"], "features": {"profiler": "tracy"}}',
                         '{"dependencies": ["doctest"], "features": {"profiler": {"dependencies": "tracy"}}}',
                         '{"dependencies": ["doctest"], "features": {"profiler": {"dependencies": [{"name": 7}]}}}'):
            with self.subTest(manifest=manifest):
                self.write("vcpkg.json", manifest)
                self.assertEqual(self.message_list(structure_check.run(self.root)), refusal)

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

    def authoring_build(self, block: str) -> list[str]:
        self.module(AUTHORING, "Nexum/Authoring", "Gui")
        self.write("CMakeLists.txt", f"add_subdirectory({CORE})\n{block}")
        return self.message_list(structure_check.run(self.root))

    def test_the_authoring_module_enters_the_build_only_inside_the_authoring_block(self) -> None:
        """[0005-CA-02] Engine/Authoring, the owner of ImGui, exists only in the development build (ADR 0049)."""
        accepted = (
            f"if(NEXUM_AUTHORING)\n  add_subdirectory({AUTHORING})\nendif()\n",
            f'IF( NEXUM_AUTHORING ) # the shell of the tools\n  if(WIN32)\n  endif()\n  add_subdirectory("{AUTHORING}")\n'
            "ENDIF()\n",
            f"if(NEXUM_AUTHORING)\nendif()\nif(NEXUM_AUTHORING)\n  add_subdirectory( {AUTHORING} )\nendif()\n",
        )
        for block in accepted:
            with self.subTest(block=block):
                self.assertEqual(self.authoring_build(block), [])
        refused = (
            f"add_subdirectory({AUTHORING})\n",
            f"add_subdirectory({AUTHORING})\nif(NEXUM_AUTHORING)\nendif()\n",
            f"if(NEXUM_AUTHORING)\nendif()\nadd_subdirectory({AUTHORING})\n",
            f"if(NEXUM_AUTHORING)\nelse()\n  add_subdirectory({AUTHORING})\nendif()\n",
            f"if(NEXUM_AUTHORING)\nelseif(WIN32)\n  add_subdirectory({AUTHORING})\nendif()\n",
            f"if(NOT NEXUM_AUTHORING)\n  add_subdirectory({AUTHORING})\nendif()\n",
            f"if(NEXUM_PROFILER)\n  add_subdirectory({AUTHORING})\nendif()\n",
            f"if(NEXUM_AUTHORING)\n  add_subdirectory({AUTHORING})\nendif()\nadd_subdirectory({AUTHORING})\n",
        )
        for block in refused:
            with self.subTest(block=block):
                self.assertEqual(self.authoring_build(block),
                                 [f"[structure] {AUTHORING}: the module enters the build outside the if(NEXUM_AUTHORING) "
                                  "block: it exists only in the development build (INV-19, ADR 0049)"])
        self.assertEqual(self.authoring_build(""),
                         [f"[structure] {AUTHORING}: the module is not added to the top-level CMakeLists.txt"])

    def test_the_authoring_block_is_read_by_the_rules_of_the_cmake_language(self) -> None:
        """[0005-CA-02] A '#' inside quotes does not hide the end of the block, a bracket comment over several lines
        hides the commands inside it, and an endif() inside a bracket argument is text."""
        self.assertEqual(
            self.authoring_build(f'if(NEXUM_AUTHORING)\n  message(STATUS "tools # shell") endif()\n'
                                 f"add_subdirectory({AUTHORING})\n"),
            [f"[structure] {AUTHORING}: the module enters the build outside the if(NEXUM_AUTHORING) block: it exists "
             "only in the development build (INV-19, ADR 0049)"])
        self.assertEqual(
            self.authoring_build(f"#[[ the shell, before the ADR 0049:\nadd_subdirectory({AUTHORING})\n]]\n"
                                 f"if(NEXUM_AUTHORING)\n  add_subdirectory({AUTHORING})\nendif()\n"),
            [])
        self.assertEqual(
            self.authoring_build(f"if(NEXUM_AUTHORING)\n  set(text [[endif()]])\n  add_subdirectory({AUTHORING})\n"
                                 "endif()\n"),
            [])

    def test_the_other_engine_modules_may_enter_the_build_outside_the_authoring_block(self) -> None:
        """[0005-CA-02] Only Engine/Authoring is kept out of the player build; the rest of the engine enters it."""
        self.module("Engine/Debug", "Nexum/Debug", "Log")
        self.assertEqual(
            self.authoring_build(f"add_subdirectory(Engine/Debug)\nif(NEXUM_AUTHORING)\n  add_subdirectory({AUTHORING})\n"
                                 "endif()\n"),
            [])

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
                     "Content/TerrainHeight.OZB", "Content/World74/CWScript74.cws"):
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
