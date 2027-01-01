import unittest

from support import TempRepositoryTest

from nexum_checks import architecture_check

CORE = "Engine/Core"
PLATFORM = "Engine/Platform"
RENDER = "Engine/Render"
DEBUG = "Engine/Debug"
AUTHORING = "Engine/Authoring"
GUI = "Engine/Authoring/Public/Nexum/Authoring/Gui.hpp"
KIT = "Kit/GridRpg"
GAME = "Games/MuOnline"
APP = "Games/MuOnline/App"
OTHER_GAME = "tests/architecture/OtherGame"
IMPORTER = "Games/MuOnline/Tools/MuImport"
OTHER_RPG = "Games/OtherRpg"
PACKER = "Games/OtherRpg/Tools/Packer"
PROOF = "Tools/VisualProof"


class ArchitectureTest(TempRepositoryTest):
    """A repository with the game module, found by its folders as in the real one."""

    def setUp(self) -> None:
        super().setUp()
        self.write(f"{GAME}/Public/Mu/ModuleIdentity.hpp", "")
        self.write(f"{GAME}/CMakeLists.txt",
                   "# The game module.\nnexum_add_library(MuOnline SOURCES Private/A.cpp PUBLIC_DEPS Nexum::Core)\n"
                   "add_custom_target(muonline_packets DEPENDS packets)\nadd_subdirectory(Tests)\nadd_subdirectory(App)\n")
        self.write(f"{APP}/CMakeLists.txt", "nexum_add_program(MuClient SOURCES Private/Main.cpp DEPS MuOnline)\n")
        self.write(f"{GAME}/Tests/CMakeLists.txt",
                   "nexum_add_tests(muonline_tests SOURCES ATest.cpp DEPS MuOnline)\n"
                   "foreach(fuzzed IN ITEMS FrameReader)\n"
                   "    nexum_add_fuzz_target(muonline_${target} SOURCES ${fuzzed}FuzzTest.cpp DEPS MuOnline)\n"
                   "endforeach()\n")

    def refused(self, path: str, content: str, expected: str) -> None:
        self.write(path, content)
        self.assert_refused(architecture_check.run(self.root), expected)

    def message_list(self, findings: list) -> list[str]:
        return [str(finding) for finding in findings]

    def assert_only(self, path: str, content: str, expected: list[str]) -> None:
        self.write(path, content)
        self.assertEqual(self.message_list(architecture_check.run(self.root)), expected)
        (self.root / path).unlink()


class LayerTests(ArchitectureTest):
    def test_the_engine_cannot_include_the_kit(self) -> None:
        for folder in (CORE, PLATFORM, RENDER):
            with self.subTest(folder=folder):
                self.refused(f"{folder}/Private/A.cpp", '#include "Nexum/GridRpg/Grid/TileGrid.hpp"\n', "INV-02")

    def test_the_engine_cannot_include_the_game_module(self) -> None:
        for folder in (CORE, PLATFORM, RENDER):
            with self.subTest(folder=folder):
                self.refused(f"{folder}/Private/A.cpp", '#include "Mu/Protocol/Framing.hpp"\n', "INV-02")

    def test_the_kit_cannot_include_the_game_module(self) -> None:
        self.refused(f"{KIT}/Private/A.cpp", '#include "Mu/ModuleIdentity.hpp"\n', "INV-02")

    def test_the_other_game_cannot_include_the_game_module(self) -> None:
        self.refused(f"{OTHER_GAME}/Private/A.cpp", '#include "Mu/ModuleIdentity.hpp"\n', "INV-02")

    def test_the_core_cannot_include_other_engine_modules(self) -> None:
        for header in ("Nexum/Platform/PlatformInfo.hpp", "Nexum/Render/Passes.hpp", "Nexum/Net/Transport.hpp"):
            with self.subTest(header=header):
                self.refused(f"{CORE}/Private/A.cpp", f'#include "{header}"\n', "Engine/Core is the base")

    def test_other_engine_modules_may_include_each_other(self) -> None:
        self.write(f"{RENDER}/Private/A.cpp", '#include "Nexum/Platform/Window.hpp"\n#include "Nexum/Core/Result.hpp"\n')
        self.assertEqual(architecture_check.run(self.root), [])

    def test_an_include_with_the_wrong_case_does_not_escape_the_rules(self) -> None:
        for header in ("nexum/gridrpg/x.hpp", "NEXUM/GRIDRPG/X.hpp", "mu/x.hpp", "MU/X.hpp"):
            with self.subTest(header=header):
                self.refused(f"{CORE}/Private/A.cpp", f'#include "{header}"\n', "INV-02")

    def test_the_public_headers_and_the_tests_follow_the_same_rules(self) -> None:
        for path in (f"{CORE}/Public/Nexum/Core/A.hpp", f"{CORE}/Tests/ATest.cpp", f"{KIT}/Tests/ATest.cpp"):
            with self.subTest(path=path):
                self.refused(path, '#include "Mu/X.hpp"\n', "INV-02")

    def test_the_game_module_may_use_the_kit_and_the_engine(self) -> None:
        self.write(f"{GAME}/Private/A.cpp", '#include "Nexum/GridRpg/A.hpp"\n#include "Nexum/Platform/B.hpp"\n')
        self.write(f"{APP}/Private/Main.cpp", '#include "Mu/ModuleIdentity.hpp"\n#include "Nexum/Core/Result.hpp"\n')
        self.assertEqual(architecture_check.run(self.root), [])

    def test_the_engine_cannot_link_the_kit_or_the_game_module(self) -> None:
        for target in ("nexum_gridrpg", "Nexum::GridRpg", "MuOnline", "MuClient", "muonline_tests",
                       "muonline_frame_reader"):
            with self.subTest(target=target):
                self.refused(f"{PLATFORM}/CMakeLists.txt", f"nexum_add_library(a PUBLIC_DEPS {target})\n", "INV-02")

    def test_the_kit_cannot_link_the_game_module(self) -> None:
        self.refused(f"{KIT}/CMakeLists.txt", "nexum_add_library(a PUBLIC_DEPS MuOnline)\n", "INV-02")

    def test_the_kit_and_the_other_game_may_link_the_kit(self) -> None:
        self.write(f"{KIT}/CMakeLists.txt", "nexum_add_library(nexum_gridrpg ALIAS Nexum::GridRpg)\n")
        self.write(f"{OTHER_GAME}/CMakeLists.txt", "nexum_add_library(other_game PUBLIC_DEPS Nexum::GridRpg)\n")
        self.assertEqual(architecture_check.run(self.root), [])

    def test_names_that_only_resemble_the_game_module_are_accepted(self) -> None:
        self.write(f"{KIT}/CMakeLists.txt", "nexum_add_library(menu_online_x PRIVATE_DEPS my_muclient2)\n")
        self.write(f"{KIT}/Private/A.cpp", '#include "Nexum/GridRpg/Menu/X.hpp"\n')
        self.assertEqual(architecture_check.run(self.root), [])

    def test_a_commented_include_is_ignored(self) -> None:
        self.write(f"{CORE}/Private/A.cpp", '// #include <SDL3/SDL.h>\n/* #include "Mu/X.hpp" */\n')
        self.assertEqual(architecture_check.run(self.root), [])


class GameAndToolTests(ArchitectureTest):
    """The games and the tools, found by their folders (ADR 0043)."""

    def setUp(self) -> None:
        super().setUp()
        self.write(f"{IMPORTER}/Public/MuImport/Formats/ModelFile.hpp", "")
        self.write(f"{IMPORTER}/CMakeLists.txt",
                   "nexum_add_library(muimport_formats SOURCES Private/A.cpp PUBLIC_DEPS Nexum::Core)\n"
                   "nexum_add_program(muimport SOURCES Private/App/Main.cpp DEPS muimport_formats MuOnline)\n"
                   "add_subdirectory(Tests)\n")
        self.write(f"{IMPORTER}/Tests/CMakeLists.txt", "nexum_add_tests(muimport_tests SOURCES ATest.cpp)\n")
        self.write(f"{OTHER_RPG}/Public/OtherRpg/Identity.hpp", "")
        self.write(f"{OTHER_RPG}/CMakeLists.txt", "nexum_add_library(OtherRpg SOURCES Private/A.cpp)\n")
        self.write(f"{PACKER}/Public/Packer/Pack.hpp", "")
        self.write(f"{PACKER}/CMakeLists.txt", "nexum_add_program(packer SOURCES Private/Main.cpp DEPS OtherRpg)\n")
        self.write(f"{PROOF}/Public/VisualProof/ImageComparison.hpp", "")
        self.write(f"{PROOF}/CMakeLists.txt",
                   "nexum_add_library(visualproof_comparison SOURCES Private/A.cpp)\n"
                   "nexum_add_program(visualproof SOURCES Private/Main.cpp DEPS visualproof_comparison)\n")

    def include_refusal(self, path: str, header: str, reason: str) -> str:
        return f"[architecture] {path}: includes <{header}>: this code {reason}"

    def link_refusal(self, path: str, reason: str) -> str:
        return f"[architecture] {path}: links a forbidden target: this code {reason}"

    def tool_reason(self, tool: str) -> str:
        return architecture_check.part_reason(architecture_check.Part("tool", tool, "", (), ()))

    def game_tool_reason(self, tool: str, game: str) -> str:
        return architecture_check.part_reason(architecture_check.Part("game-tool", tool, game, (), ()))

    def game_reason(self, game: str) -> str:
        return architecture_check.part_reason(architecture_check.Part("game", game, game, (), ()))

    def test_the_setup_has_no_findings(self) -> None:
        self.assertEqual(architecture_check.run(self.root), [])

    def test_the_reasons_name_the_part_and_the_rule(self) -> None:
        self.assertEqual(self.game_reason(OTHER_RPG),
                         f"must not depend on the game {OTHER_RPG}: the dependencies only go down, and each game "
                         "stands alone (INV-02, ADR 0043)")
        self.assertEqual(self.tool_reason(PROOF),
                         f"must not depend on the tool {PROOF}: no layer and no game depends on a tool, and no tool "
                         "enters the player build (INV-02, ADR 0043)")
        self.assertEqual(self.game_tool_reason(IMPORTER, GAME),
                         f"must not depend on the tool {IMPORTER}: only the tools of {GAME} may (INV-02, ADR 0043)")

    def test_the_layers_and_the_game_cannot_include_a_tool(self) -> None:
        """[0003-CA-01] The engine, the kit and the code of a game never depend on a tool, of either folder."""
        for path in (f"{CORE}/Private/A.cpp", f"{RENDER}/Public/Nexum/Render/A.hpp", f"{KIT}/Private/A.cpp",
                     f"{GAME}/Private/A.cpp", f"{APP}/Private/Main.cpp", f"{GAME}/Tests/ATest.cpp",
                     f"{GAME}/Private/Tools/A.cpp", f"{OTHER_GAME}/Private/A.cpp"):
            for header, reason in (("MuImport/Formats/ModelFile.hpp", self.game_tool_reason(IMPORTER, GAME)),
                                   ("VisualProof/ImageComparison.hpp", self.tool_reason(PROOF))):
                with self.subTest(path=path, header=header):
                    self.assert_only(path, f'#include "{header}"\n', [self.include_refusal(path, header, reason)])

    def test_the_layers_and_the_game_cannot_link_a_tool(self) -> None:
        """[0003-CA-01] The same rule for the targets of the CMake files."""
        for path in (f"{PLATFORM}/CMakeLists.txt", f"{KIT}/Tests/CMakeLists.txt", f"{GAME}/Private/Extra.cmake",
                     f"{GAME}/Private/Tools/CMakeLists.txt", f"{OTHER_GAME}/CMakeLists.txt"):
            for target, reason in (("muimport_formats", self.game_tool_reason(IMPORTER, GAME)),
                                   ("muimport", self.game_tool_reason(IMPORTER, GAME)),
                                   ("visualproof", self.tool_reason(PROOF))):
                with self.subTest(path=path, target=target):
                    self.assert_only(path, f"nexum_add_library(probe PRIVATE_DEPS {target})\n",
                                     [self.link_refusal(path, reason)])

    def test_the_tools_of_a_game_may_use_the_layers_their_game_and_the_tools_folder(self) -> None:
        """[0003-CA-01] Games/<Game>/Tools/ may use the engine, the kit, its game and Tools/ (ADR 0043)."""
        self.write(f"{IMPORTER}/Private/App/A.cpp",
                   '#include "Nexum/Core/Result.hpp"\n#include "Nexum/GridRpg/A.hpp"\n#include "Mu/ModuleIdentity.hpp"\n'
                   '#include "VisualProof/ImageComparison.hpp"\n#include "MuImport/Formats/ModelFile.hpp"\n')
        self.write(f"{IMPORTER}/Tests/Extra.cmake",
                   "nexum_add_tests(probe DEPS Nexum::Core Nexum::GridRpg MuOnline visualproof_comparison muimport_formats)\n")
        self.assertEqual(architecture_check.run(self.root), [])

    def test_the_tools_of_a_game_cannot_use_another_game_or_its_tools(self) -> None:
        """[0003-CA-01] A tool of one game never depends on another game, nor on the tools of another game."""
        path = f"{IMPORTER}/Private/A.cpp"
        for header, reason in (("OtherRpg/Identity.hpp", self.game_reason(OTHER_RPG)),
                               ("Packer/Pack.hpp", self.game_tool_reason(PACKER, OTHER_RPG))):
            with self.subTest(header=header):
                self.assert_only(path, f'#include "{header}"\n', [self.include_refusal(path, header, reason)])
        path = f"{IMPORTER}/Tests/Extra.cmake"
        for target, reason in (("OtherRpg", self.game_reason(OTHER_RPG)),
                               ("packer", self.game_tool_reason(PACKER, OTHER_RPG))):
            with self.subTest(target=target):
                self.assert_only(path, f"nexum_add_tests(probe DEPS {target})\n", [self.link_refusal(path, reason)])

    def test_a_game_cannot_use_another_game_or_its_tools(self) -> None:
        """[0003-CA-01] Each game stands alone."""
        cases = (
            (f"{GAME}/Private/A.cpp", "OtherRpg/Identity.hpp", self.game_reason(OTHER_RPG)),
            (f"{GAME}/Private/A.cpp", "Packer/Pack.hpp", self.game_tool_reason(PACKER, OTHER_RPG)),
            (f"{OTHER_RPG}/Private/A.cpp", "Mu/ModuleIdentity.hpp", self.game_reason(GAME)),
            (f"{OTHER_RPG}/Private/A.cpp", "MuImport/Formats/ModelFile.hpp", self.game_tool_reason(IMPORTER, GAME)),
            (f"{PACKER}/Private/A.cpp", "Mu/ModuleIdentity.hpp", self.game_reason(GAME)),
        )
        for path, header, reason in cases:
            with self.subTest(path=path, header=header):
                self.assert_only(path, f'#include "{header}"\n', [self.include_refusal(path, header, reason)])
        path = f"{OTHER_RPG}/Private/Extra.cmake"
        for target, reason in (("MuOnline", self.game_reason(GAME)), ("MuClient", self.game_reason(GAME)),
                               ("muonline_frame_reader", self.game_reason(GAME))):
            with self.subTest(target=target):
                self.assert_only(path, f"nexum_add_library(probe DEPS {target})\n", [self.link_refusal(path, reason)])

    def test_the_tools_folder_cannot_use_the_tools_of_a_game(self) -> None:
        """[0003-CA-01] Tools/ serves every game, so it never depends on the tools of one."""
        path = f"{PROOF}/Private/A.cpp"
        header = "MuImport/Formats/ModelFile.hpp"
        self.assert_only(path, f'#include "{header}"\n',
                         [self.include_refusal(path, header, self.game_tool_reason(IMPORTER, GAME))])
        path = f"{PROOF}/Tests/CMakeLists.txt"
        self.assert_only(path, "nexum_add_tests(probe DEPS muimport_formats)\n",
                         [self.link_refusal(path, self.game_tool_reason(IMPORTER, GAME))])

    def test_the_tools_folder_may_use_the_layers_the_games_and_any_library(self) -> None:
        self.write(f"{PROOF}/Private/Main.cpp",
                   '#include <SDL3/SDL.h>\n#include "Mu/X.hpp"\n#include <windows.h>\n#include "OtherRpg/Identity.hpp"\n'
                   '#include <jpeglib.h>\n#include "Nexum/GridRpg/A.hpp"\n')
        self.write(f"{PROOF}/Tests/CMakeLists.txt", "nexum_add_tests(probe DEPS MuOnline OtherRpg SDL3::SDL3 JPEG::JPEG)\n")
        self.assertEqual(architecture_check.run(self.root), [])

    def test_games_and_tools_are_found_by_their_folders(self) -> None:
        """[0003-CA-01] A new game and its tool are guarded without any list written by hand."""
        self.write("Games/Third/Public/Third/A.hpp", "")
        self.write("Games/Third/CMakeLists.txt",
                   "nexum_add_library(third_game SOURCES Private/A.cpp)\n"
                   "nexum_add_fuzz_target(third_${reader} SOURCES A.cpp)\n")
        self.write("Games/Third/Tools/Baker/CMakeLists.txt", "nexum_add_program(baker SOURCES Private/Main.cpp)\n")
        path = f"{CORE}/Private/A.cpp"
        for header, reason in (("Third/A.hpp", self.game_reason("Games/Third")),
                               ("Baker/Bake.hpp", self.game_tool_reason("Games/Third/Tools/Baker", "Games/Third"))):
            with self.subTest(header=header):
                self.assert_only(path, f'#include "{header}"\n', [self.include_refusal(path, header, reason)])
        path = f"{CORE}/CMakeLists.txt"
        for target, reason in (("third_game", self.game_reason("Games/Third")),
                               ("third_reader", self.game_reason("Games/Third")),
                               ("baker", self.game_tool_reason("Games/Third/Tools/Baker", "Games/Third"))):
            with self.subTest(target=target):
                self.assert_only(path, f"nexum_add_library(probe PRIVATE_DEPS {target})\n",
                                 [self.link_refusal(path, reason)])

    def test_a_target_named_only_by_a_variable_forbids_nothing(self) -> None:
        self.write(f"{PACKER}/Tests/CMakeLists.txt", "nexum_add_tests(${name} SOURCES ATest.cpp)\n")
        self.write(f"{CORE}/CMakeLists.txt", "nexum_add_library(nexum_core ALIAS Nexum::Core SOURCES Private/A.cpp)\n")
        self.assertEqual(architecture_check.run(self.root), [])

    def test_folders_that_only_resemble_the_tools_of_a_game_are_game_code(self) -> None:
        """[0003-CA-01] Only Games/<Game>/Tools/<Tool> is a tool: Private/Tools/ and App/Tools/ belong to the game."""
        self.write(f"{GAME}/Private/Tools/CMakeLists.txt", "nexum_add_library(mu_helper SOURCES A.cpp)\n")
        self.write(f"{APP}/Tools/Baker/CMakeLists.txt", "nexum_add_program(mu_baker SOURCES A.cpp)\n")
        parts = {part.name: part for part in architecture_check.discover(self.root)}
        self.assertEqual(sorted(parts), [GAME, IMPORTER, OTHER_RPG, PACKER, PROOF])
        self.assertEqual(parts[GAME].headers, ("Mu",))
        self.assertIn("mu_helper", parts[GAME].targets)
        self.assertIn("mu_baker", parts[GAME].targets)
        self.assertEqual(parts[IMPORTER].headers, ("MuImport",))
        self.assertEqual(parts[IMPORTER].targets, ("muimport", "muimport_formats", "muimport_tests"))
        self.assertEqual(parts[IMPORTER].game, GAME)
        self.assertEqual(parts[PROOF].game, "")


class OwnerTests(ArchitectureTest):
    def refused(self, path: str, content: str, expected: str = "INV-10") -> None:
        super().refused(path, content, expected)

    def test_sdl_is_refused_outside_its_modules(self) -> None:
        for path in (f"{CORE}/Private/A.cpp", f"{KIT}/Private/A.cpp", f"{GAME}/Private/A.cpp",
                     f"{APP}/Private/Main.cpp", f"{OTHER_GAME}/A.cpp", "tests/support/A.cpp",
                     f"{IMPORTER}/Private/A.cpp"):
            with self.subTest(path=path):
                self.refused(path, "#include <SDL3/SDL.h>\n")

    def test_sdl_is_refused_in_the_public_headers_and_tests_of_the_platform_module(self) -> None:
        for path in (f"{PLATFORM}/Public/Nexum/Platform/A.hpp", f"{PLATFORM}/Tests/ATest.cpp"):
            with self.subTest(path=path):
                self.refused(path, "#include <SDL3/SDL.h>\n")

    def test_the_platform_and_render_modules_may_use_sdl(self) -> None:
        self.write(f"{PLATFORM}/Private/A.cpp", "#include <SDL3/SDL.h>\n#include <windows.h>\n")
        self.write(f"{PLATFORM}/CMakeLists.txt", "nexum_add_library(a PRIVATE_DEPS SDL3::SDL3)\n")
        self.write(f"{RENDER}/Private/A.cpp", "#include <SDL3/SDL_gpu.h>\n")
        self.write(f"{RENDER}/CMakeLists.txt", "nexum_add_library(b PRIVATE_DEPS SDL3::SDL3)\n")
        self.assertEqual(architecture_check.run(self.root), [])

    def test_the_tests_of_the_platform_module_cannot_link_sdl(self) -> None:
        self.refused(f"{PLATFORM}/Tests/CMakeLists.txt", "nexum_add_tests(a DEPS SDL3::SDL3)\n")

    def test_a_program_cannot_link_sdl_directly(self) -> None:
        self.refused(f"{APP}/CMakeLists.txt", "nexum_add_program(a DEPS SDL3::SDL3)\n")

    def test_operating_system_headers_are_refused_outside_the_platform_module(self) -> None:
        for header in ("windows.h", "Windows.h", "unistd.h", "sys/socket.h", "winsock2.h"):
            with self.subTest(header=header):
                self.refused(f"{RENDER}/Private/A.cpp", f"#include <{header}>\n")

    def test_each_engine_library_stays_in_its_module(self) -> None:
        cases = (
            ("#include <asio.hpp>\n", "Engine/Net/Private/A.cpp"),
            ("#include <entt/entity/registry.hpp>\n", "Engine/World/Private/A.cpp"),
            ("#include <RmlUi/Core.h>\n", "Engine/Ui/Private/A.cpp"),
            ("#include <imgui.h>\n", "Engine/Authoring/Private/A.cpp"),
            ("#include <tracy/Tracy.hpp>\n", "Engine/Debug/Private/A.cpp"),
            ("#include <miniaudio.h>\n", "Engine/Audio/Private/A.cpp"),
            ("#include <glm/vec3.hpp>\n", "Engine/Core/Private/A.cpp"),
        )
        for content, owner in cases:
            with self.subTest(content=content):
                self.write(owner, content)
                self.assertEqual(architecture_check.run(self.root), [])
                (self.root / owner).unlink()
                self.refused(f"{GAME}/Private/A.cpp", content)
                (self.root / f"{GAME}/Private/A.cpp").unlink()
                self.refused(f"{RENDER}/Public/Nexum/Render/A.hpp", content)
                (self.root / f"{RENDER}/Public/Nexum/Render/A.hpp").unlink()

    def test_engine_libraries_cannot_be_linked_outside_their_module(self) -> None:
        for target in ("EnTT::EnTT", "imgui::imgui", "Tracy::TracyClient", "RmlUi::Core", "glm::glm", "asio::asio"):
            with self.subTest(target=target):
                self.refused(f"{GAME}/Private/Extra.cmake", f"nexum_add_library(probe PRIVATE_DEPS {target})\n")

    def test_imgui_stays_in_the_three_places_of_the_authoring_module(self) -> None:
        """[0005-CA-02] The Private folder, the CMakeLists.txt and the single header of Engine/Authoring (ADR 0049)."""
        self.write(f"{AUTHORING}/Private/Shell.cpp", "#include <imgui.h>\n#include <imgui_internal.h>\n")
        self.write(f"{AUTHORING}/Private/Bridge/DrawBridge.cpp",
                   '#include "imgui.h"\n#include "imstb_textedit.h"\n#include "imgui_stdlib.h"\n')
        self.write(GUI, "#pragma once\n\n#include <imgui.h>\n")
        self.write(f"{AUTHORING}/CMakeLists.txt",
                   "nexum_add_library(nexum_authoring ALIAS Nexum::Authoring PUBLIC_DEPS imgui::imgui)\n")
        self.assertEqual(architecture_check.run(self.root), [])

    def test_imgui_is_refused_everywhere_else_even_in_the_debug_module(self) -> None:
        """[0005-CA-02] Engine/Debug was the owner before the ADR 0049, and it enters the player build."""
        reason = ("must not use imgui: only Engine/Authoring/Private/, Engine/Authoring/Public/Nexum/Authoring/Gui.hpp "
                  "may (INV-10)")
        for path in (f"{DEBUG}/Private/Log.cpp", f"{DEBUG}/Public/Nexum/Debug/Console.hpp",
                     f"{AUTHORING}/Public/Nexum/Authoring/Shell.hpp", f"{AUTHORING}/Public/Nexum/Authoring/Gui/Extra.hpp",
                     f"{AUTHORING}/Public/Nexum/Gui.hpp", f"{AUTHORING}/Tests/ShellTest.cpp", f"{RENDER}/Private/A.cpp",
                     f"{PLATFORM}/Private/A.cpp", f"{KIT}/Private/A.cpp", f"{GAME}/Private/Viewer/ModelsPanel.cpp",
                     f"{APP}/Private/Main.cpp", f"{IMPORTER}/Private/A.cpp", f"{OTHER_GAME}/A.cpp", "tests/support/A.cpp"):
            for header in ("imgui.h", "imgui_stdlib.h", "imconfig.h", "imgui/imgui.h"):
                with self.subTest(path=path, header=header):
                    self.assert_only(path, f"#include <{header}>\n",
                                     [f"[architecture] {path}: includes <{header}>: this code {reason}"])
        for path in (f"{DEBUG}/CMakeLists.txt", f"{AUTHORING}/Tests/CMakeLists.txt", f"{RENDER}/CMakeLists.txt",
                     f"{GAME}/Private/Extra.cmake"):
            with self.subTest(path=path):
                self.assert_only(path, "nexum_add_library(probe PRIVATE_DEPS imgui::imgui)\n",
                                 [f"[architecture] {path}: links a forbidden target: this code {reason}"])

    def test_the_internals_of_imgui_stay_in_the_private_folder_of_the_authoring_module(self) -> None:
        """[0005-CA-02] imgui_internal.h and the stb files of ImGui, not even in the single header (ADR 0049)."""
        reason = "must not use imgui-internal: only Engine/Authoring/Private/ may (INV-10)"
        for path in (GUI, f"{AUTHORING}/Public/Nexum/Authoring/Shell.hpp", f"{AUTHORING}/Tests/ShellTest.cpp",
                     f"{DEBUG}/Private/A.cpp", f"{GAME}/Private/Viewer/ModelsPanel.cpp"):
            for header in ("imgui_internal.h", "IMGUI_INTERNAL.H", "imstb_textedit.h", "imstb_truetype.h"):
                with self.subTest(path=path, header=header):
                    self.assert_only(path, f'#include "{header}"\n',
                                     [f"[architecture] {path}: includes <{header}>: this code {reason}"])

    def test_glm_stays_in_the_math_header_and_the_private_part_of_the_core(self) -> None:
        """[0003-CA-01] The GLM types are the vocabulary of the engine, through one public header of the core."""
        for path in (f"{CORE}/Public/Nexum/Core/Math.hpp", f"{CORE}/Private/Math.cpp"):
            with self.subTest(path=path):
                self.write(path, "#include <glm/vec3.hpp>\n#include <glm/gtc/quaternion.hpp>\n")
                self.assertEqual(architecture_check.run(self.root), [])
                (self.root / path).unlink()
        self.write(f"{CORE}/CMakeLists.txt", "nexum_add_library(nexum_core PUBLIC_DEPS glm::glm-header-only)\n")
        self.assertEqual(architecture_check.run(self.root), [])
        reason = "must not use glm: only Engine/Core/Private/, Engine/Core/Public/Nexum/Core/Math.hpp may (INV-10)"
        for path in (f"{CORE}/Public/Nexum/Core/Other.hpp", f"{CORE}/Public/Nexum/Core/Math/Vector.hpp",
                     f"{CORE}/Tests/MathTest.cpp", f"{RENDER}/Private/A.cpp", f"{IMPORTER}/Private/A.cpp"):
            with self.subTest(path=path):
                self.assert_only(path, "#include <glm/vec3.hpp>\n",
                                 [f"[architecture] {path}: includes <glm/vec3.hpp>: this code {reason}"])

    def test_yyjson_stays_in_the_private_part_and_the_cmake_file_of_the_core(self) -> None:
        """[0006-CA-03] The JSON library is used only behind the neutral reader of the core (ADR 0050)."""
        self.write(f"{CORE}/Private/Json.cpp", "#include <yyjson.h>\n")
        self.write(f"{CORE}/Private/Json/Document.cpp", '#include "yyjson.h"\n')
        self.write(f"{CORE}/CMakeLists.txt",
                   "find_package(yyjson CONFIG REQUIRED)\n"
                   "nexum_add_library(nexum_core ALIAS Nexum::Core PRIVATE_DEPS yyjson::yyjson)\n")
        self.assertEqual(architecture_check.run(self.root), [])

    def test_yyjson_is_refused_everywhere_else_even_in_the_public_reader_and_the_tests_of_the_core(self) -> None:
        """[0006-CA-03] Not in the public header of the reader, the tests of the core or any other module (INV-10)."""
        reason = "must not use yyjson: only Engine/Core/Private/ may (INV-10)"
        for path in (f"{CORE}/Public/Nexum/Core/Json.hpp", f"{CORE}/Public/Nexum/Core/Math.hpp",
                     f"{CORE}/Tests/JsonTest.cpp", f"{CORE}/Tests/Fuzz/JsonFuzzTest.cpp", f"{PLATFORM}/Private/A.cpp",
                     f"{AUTHORING}/Private/A.cpp", f"{KIT}/Private/A.cpp", f"{GAME}/Private/Characters/A.cpp",
                     f"{APP}/Private/Main.cpp", f"{IMPORTER}/Private/A.cpp", f"{OTHER_GAME}/A.cpp",
                     "tests/support/A.cpp"):
            for header in ("yyjson.h", "YYJSON.H", "yyjson/yyjson.h"):
                with self.subTest(path=path, header=header):
                    self.assert_only(path, f"#include <{header}>\n",
                                     [f"[architecture] {path}: includes <{header}>: this code {reason}"])
        for path in (f"{CORE}/Tests/CMakeLists.txt", f"{PLATFORM}/CMakeLists.txt", f"{KIT}/CMakeLists.txt",
                     f"{GAME}/Private/Extra.cmake", f"{IMPORTER}/CMakeLists.txt"):
            for content in ("nexum_add_library(probe PRIVATE_DEPS yyjson::yyjson)\n",
                            "find_package(yyjson CONFIG REQUIRED)\n",
                            'find_path(YYJSON_INCLUDE_DIR "yyjson.h")\n'):
                with self.subTest(path=path, content=content):
                    self.assert_only(path, content,
                                     [f"[architecture] {path}: links a forbidden target: this code {reason}"])

    def test_the_neutral_reader_and_names_that_only_contain_yyjson_are_accepted(self) -> None:
        """[0006-CA-03] The game reads JSON through Nexum/Core/Json.hpp; only the library itself is refused."""
        self.write(f"{GAME}/Private/Characters/CharactersData.cpp",
                   '#include "Nexum/Core/Json.hpp"\n#include "Mu/Characters/YyjsonFree.hpp"\n')
        self.write(f"{GAME}/Private/Extra.cmake",
                   "nexum_add_tests(muonline_json_tests DEPS Nexum::Core nexum_core_json my_yyjson_probe)\n")
        self.write(f"{CORE}/Tests/CMakeLists.txt", "nexum_add_fuzz_target(nexum_core_json SOURCES JsonFuzzTest.cpp)\n")
        self.assertEqual(architecture_check.run(self.root), [])

    def test_libjpeg_turbo_stays_in_the_texture_reader_of_the_importer(self) -> None:
        """[0003-CA-01] The JPEG decoder is hidden in Private/Formats/Texture of the MuImport."""
        self.write(f"{IMPORTER}/Private/Formats/Texture/JpegImage.cpp", "#include <jpeglib.h>\n#include <jerror.h>\n")
        self.write(f"{IMPORTER}/CMakeLists.txt", "nexum_add_library(muimport_formats PRIVATE_DEPS JPEG::JPEG)\n")
        self.assertEqual(architecture_check.run(self.root), [])
        reason = f"must not use libjpeg-turbo: only {IMPORTER}/Private/Formats/Texture/ may (INV-10)"
        for path in (f"{IMPORTER}/Private/Convert/A.cpp", f"{IMPORTER}/Public/MuImport/Formats/A.hpp",
                     f"{IMPORTER}/Tests/ATest.cpp", f"{GAME}/Private/A.cpp", "Engine/Assets/Private/A.cpp",
                     f"{PACKER}/Private/A.cpp"):
            for header in ("jpeglib.h", "turbojpeg.h"):
                with self.subTest(path=path, header=header):
                    self.assert_only(path, f"#include <{header}>\n",
                                     [f"[architecture] {path}: includes <{header}>: this code {reason}"])
        for path in (f"{IMPORTER}/Tests/CMakeLists.txt", f"{GAME}/Private/Extra.cmake", f"{PACKER}/CMakeLists.txt"):
            for target in ("JPEG::JPEG", "libjpeg-turbo::turbojpeg"):
                with self.subTest(path=path, target=target):
                    self.assert_only(path, f"nexum_add_library(probe PRIVATE_DEPS {target})\n",
                                     [f"[architecture] {path}: links a forbidden target: this code {reason}"])

    def test_cgltf_stays_in_the_tests_of_the_importer(self) -> None:
        """[0003-CA-01] cgltf only reads back, in the tests, the glTF the importer writes."""
        self.write(f"{IMPORTER}/Tests/GltfExportTest.cpp", '#include "cgltf.h"\n')
        self.write(f"{IMPORTER}/Tests/CMakeLists.txt",
                   'find_path(CGLTF_INCLUDE_DIRS "cgltf.h")\n'
                   "target_include_directories(muimport_gltf_tests PRIVATE ${CGLTF_INCLUDE_DIRS})\n")
        self.assertEqual(architecture_check.run(self.root), [])
        reason = f"must not use cgltf: only {IMPORTER}/Tests/ may (INV-10)"
        for path in (f"{IMPORTER}/Private/Output/GltfExport.cpp", f"{IMPORTER}/Public/MuImport/A.hpp",
                     f"{GAME}/Private/A.cpp", f"{CORE}/Private/A.cpp"):
            for header in ("cgltf.h", "cgltf_write.h"):
                with self.subTest(path=path, header=header):
                    self.assert_only(path, f'#include "{header}"\n',
                                     [f"[architecture] {path}: includes <{header}>: this code {reason}"])
        path = f"{IMPORTER}/Private/Extra.cmake"
        self.assert_only(path, "target_include_directories(muimport PRIVATE ${CGLTF_INCLUDE_DIRS})\n",
                         [f"[architecture] {path}: links a forbidden target: this code {reason}"])


class AreaTests(TempRepositoryTest):
    """The areas inside the kit and inside each game, declared in areas.txt (P-0037, ADR 0053).

    The module of these tests, Games/OtherRpg, is not in the repository and is named nowhere in the check.
    """

    LIST = f"{OTHER_RPG}/areas.txt"
    WORLD = f"{OTHER_RPG}/Private/World/View.cpp"

    def setUp(self) -> None:
        super().setUp()
        self.write(f"{OTHER_RPG}/Public/OtherRpg/Identity.hpp", "")
        self.write(f"{OTHER_RPG}/Public/OtherRpg/Packets/Packet.hpp", "")
        self.write(f"{OTHER_RPG}/Public/OtherRpg/Session/Epoch.hpp", '#include "OtherRpg/Packets/Packet.hpp"\n')
        self.write(self.WORLD, '#include "OtherRpg/Session/Epoch.hpp"\n')
        self.write(self.LIST, "# The areas.\nPackets:\nSession: Packets\nWorld: Session  # only the epoch\n")

    def assert_findings(self, *expected: str) -> None:
        self.assertEqual([str(finding) for finding in architecture_check.run(self.root)],
                         [f"[architecture] {message} (ADR 0053)" for message in expected])

    def undeclared(self, line: int, header: str) -> str:
        return (f"{self.WORLD}: line {line}: includes <{header}>: the area World does not declare the area Packets in "
                f"{self.LIST}, line 4")

    def test_a_new_module_with_areas_enters_by_its_folder(self) -> None:
        """[0008-CA-04] A new game and a new kit, with their declared uses, need no change in the check."""
        self.assert_findings()
        self.write("Kit/OtherKit/Private/Paths/Path.cpp", '#include "Nexum/OtherKit/Cells/Cell.hpp"\n')
        self.write("Kit/OtherKit/Public/Nexum/OtherKit/Cells/Cell.hpp", "")
        self.write("Kit/OtherKit/areas.txt", "Cells:\nPaths:\n")
        self.write(f"{OTHER_GAME}/Private/A.cpp",
                   '#include "Nexum/OtherKit/Cells/Cell.hpp"\n#include "Nexum/OtherKit/Paths/Path.hpp"\n')
        self.assert_findings("Kit/OtherKit/Private/Paths/Path.cpp: line 1: includes <Nexum/OtherKit/Cells/Cell.hpp>: "
                             "the area Paths does not declare the area Cells in Kit/OtherKit/areas.txt, line 2")
        self.write("Kit/OtherKit/areas.txt", "Cells:\nPaths: Cells\n")
        self.assert_findings()

    def test_an_include_of_an_undeclared_area_is_refused(self) -> None:
        """[0008-CA-04] An area only includes the areas of its line, even when it reaches the other through them."""
        self.write(self.WORLD, '#include "OtherRpg/Session/Epoch.hpp"\n\n#include "OtherRpg/Packets/Packet.hpp"\n')
        self.assert_findings(self.undeclared(3, "OtherRpg/Packets/Packet.hpp"))

    def test_the_public_headers_follow_the_list_too(self) -> None:
        """[0008-CA-04] The area of a public header is its folder below the include folder of the module."""
        path = f"{OTHER_RPG}/Public/OtherRpg/Packets/Deep/Reader.hpp"
        self.write(path, '#include "OtherRpg/Packets/Packet.hpp"\n#include "OtherRpg/World/View.hpp"\n')
        self.assert_findings(f"{path}: line 2: includes <OtherRpg/World/View.hpp>: the area Packets does not declare "
                             f"the area World in {self.LIST}, line 2")

    def test_other_ways_to_write_an_include_do_not_escape(self) -> None:
        """[0008-CA-04] Brackets, spaces, the wrong case, a way around and a path from the file reach the same area."""
        for written, header in (
            ("#include <OtherRpg/Packets/Packet.hpp>", "OtherRpg/Packets/Packet.hpp"),
            ('  #  include "OtherRpg/Packets/Packet.hpp"', "OtherRpg/Packets/Packet.hpp"),
            ('#include "otherrpg/packets/Packet.hpp"', "otherrpg/packets/Packet.hpp"),
            ('#include "OtherRpg/Session/../Packets/Packet.hpp"', "OtherRpg/Session/../Packets/Packet.hpp"),
            ('#include "OtherRpg\\Packets\\Packet.hpp"', "OtherRpg\\Packets\\Packet.hpp"),
            ('#include "../../Public/OtherRpg/Packets/Packet.hpp"', "../../Public/OtherRpg/Packets/Packet.hpp"),
            # Generated in the build folder, so the file is not in the repository.
            ('#include "OtherRpg/Packets/Generated/Login.hpp"', "OtherRpg/Packets/Generated/Login.hpp"),
        ):
            with self.subTest(written=written):
                self.write(self.WORLD, f"{written}\n")
                self.assert_findings(self.undeclared(1, header))

    def test_a_private_header_beside_the_file_is_found(self) -> None:
        """[0008-CA-04] A path from the folder of the file belongs to the area where the header is."""
        self.write(f"{OTHER_RPG}/Private/Packets/Bytes.hpp", "")
        self.write(f"{OTHER_RPG}/Private/World/Cells.hpp", "")
        self.write(self.WORLD, '#include "Cells.hpp"\n#include "../Packets/Bytes.hpp"\n')
        self.assert_findings(self.undeclared(2, "../Packets/Bytes.hpp"))

    def test_comments_do_not_count_and_keep_the_lines(self) -> None:
        """[0008-CA-04] A commented include is no use, and a comment before an include does not move its line."""
        self.write(self.WORLD, '// #include "OtherRpg/Packets/A.hpp"\n/*\n#include "OtherRpg/Packets/B.hpp"\n*/\n'
                               '// The folder Packets/*.hpp\n#include "OtherRpg/Packets/Packet.hpp"\n/* The end. */\n')
        self.assert_findings(self.undeclared(6, "OtherRpg/Packets/Packet.hpp"))

    def test_an_area_missing_from_the_list_is_refused(self) -> None:
        """[0008-CA-04] A folder of Public or Private with files needs a line; an empty one is no area."""
        (self.root / OTHER_RPG / "Private" / "Empty").mkdir()
        for folder in ("Private/Rules", "Public/OtherRpg/Rules"):
            with self.subTest(folder=folder):
                file = self.write(f"{OTHER_RPG}/{folder}/Rule.hpp", '#include "OtherRpg/Packets/Packet.hpp"\n')
                self.assert_findings(f"{self.LIST}: line 4: the list ends without the area Rules, which has files in "
                                     f"{folder}: add a line for it")
                file.unlink()

    def test_a_declared_area_that_does_not_exist_is_refused(self) -> None:
        """[0008-CA-04] A line without a folder, or a use of an area without a line."""
        self.write(self.LIST, "Packets:\nSession: Packets\nWorld: Session\nRules: World\n")
        self.assert_findings(f"{self.LIST}: line 4: the area Rules does not exist: no file in Public/OtherRpg/Rules or "
                             "Private/Rules")
        self.write(self.LIST, "Packets:\nSession: Packets\nWorld: Session, Rules\n")
        self.assert_findings(f"{self.LIST}: line 3: the area World uses the area Rules, which has no line in this list")

    def test_a_list_with_a_circle_is_refused(self) -> None:
        """[0008-CA-04] Two areas, three areas, one area alone, and a circle beside areas that are not in it."""
        for content, line, circle in (
            ("Packets: Session\nSession: Packets\nWorld: Session\n", 1, "Packets -> Session -> Packets"),
            ("Packets: World\nSession: Packets\nWorld: Session\n", 1, "Packets -> World -> Session -> Packets"),
            ("Packets:\nSession: Packets, Session\nWorld: Session\n", 2, "Session -> Session"),
            ("World: Session\nPackets: Session\nSession: Packets\n", 2, "Packets -> Session -> Packets"),
        ):
            with self.subTest(content=content):
                self.write(self.LIST, content)
                self.assert_findings(f"{self.LIST}: line {line}: the areas use each other in a circle: {circle}")

    def test_a_line_that_cannot_be_read_is_refused(self) -> None:
        """[0008-CA-04] A line in another form, or a second line of the same area, never passes in silence."""
        good = "Packets:\nSession: Packets\nWorld: Session\n"
        for written in ("Rules", "Rules: World,", "Rules: World Session", "rules:", ": World"):
            with self.subTest(written=written):
                self.write(self.LIST, f"{good}{written}\n")
                self.assert_findings(f"{self.LIST}: line 4: write 'Area: OtherArea, OtherArea', or 'Area:' when it uses "
                                     f"no other (in '{written}')")
        self.write(self.LIST, f"{good}World: Packets\n")
        self.assert_findings(f"{self.LIST}: line 4: the area World is already on line 3")

    def test_a_module_with_areas_needs_the_list(self) -> None:
        """[0008-CA-04] Without the file, two areas are refused, and one alone has nothing to keep apart."""
        (self.root / self.LIST).unlink()
        self.assert_findings(f"{self.LIST}: this file is missing: the module has the areas Packets, Session, World, and "
                             "each one needs a line with the areas it uses")
        self.write("Kit/OtherKit/Private/Cells/Cell.cpp", "")
        self.write(f"{OTHER_GAME}/Private/A.cpp", '#include "Nexum/OtherKit/Cells/Cell.hpp"\n')
        self.write(self.LIST, "Packets:\nSession: Packets\nWorld: Session\n")
        self.assert_findings()

    def test_a_file_outside_the_areas_is_no_bridge_between_them(self) -> None:
        """[0008-CA-04] Every area may include a header of the root of the module, so that header uses no area."""
        self.write(self.WORLD, '#include "OtherRpg/Identity.hpp"\n#include "Nexum/Core/Result.hpp"\n#include <vector>\n')
        self.assert_findings()
        path = f"{OTHER_RPG}/Public/OtherRpg/Identity.hpp"
        self.write(path, '#include "OtherRpg/Packets/Packet.hpp"\n')
        self.assert_findings(f"{path}: line 1: includes <OtherRpg/Packets/Packet.hpp>: a file outside the areas must "
                             "not use the area Packets")

    def test_the_tests_the_program_and_the_tools_use_every_area(self) -> None:
        """[0008-CA-04] Only Public and Private follow the list."""
        for path in (f"{OTHER_RPG}/Tests/World/ViewTest.cpp", f"{OTHER_RPG}/App/Private/World/Main.cpp",
                     f"{PACKER}/Private/World/Pack.cpp"):
            self.write(path, '#include "OtherRpg/Packets/Packet.hpp"\n')
        self.assert_findings()

    def test_a_text_of_several_lines_is_no_use_and_hides_none(self) -> None:
        """The line of an include inside a text includes nothing, and a comment that opens inside one hides nothing."""
        for text in ('R"(\n{}\n)"', 'u8R"--(\n)" {}\n{}\n)--"', '"one \\\n{} \\\ntwo"'):
            with self.subTest(text=text):
                code = text.replace("{}", '#include <OtherRpg/Packets/A.hpp>')
                self.write(self.WORLD, f"const char* text = {code};\n")
                self.assert_findings()
                code = text.replace("{}", "/*")
                self.write(self.WORLD, f'const char* text = {code};\n#include "OtherRpg/Packets/Packet.hpp"\n// */\n')
                self.assert_findings(self.undeclared(code.count("\n") + 2, "OtherRpg/Packets/Packet.hpp"))


class OtherGameUseTests(TempRepositoryTest):
    """Every area of the kit is used by the other game of the tests too (P-0084).

    The check names no area: the ones of these tests, Camera and Cells, are found by their folders.
    """

    LIST = f"{KIT}/areas.txt"
    CAMERA = f"{KIT}/Public/Nexum/GridRpg/Camera"
    CELLS = f"{KIT}/Public/Nexum/GridRpg/Cells"
    HERO = f"{OTHER_GAME}/Private/Hero.cpp"
    USES_CAMERA = '#include "Nexum/GridRpg/Camera/Aerial.hpp"\n'
    USES_CELLS = '#include "Nexum/GridRpg/Cells/Cell.hpp"\n'

    def setUp(self) -> None:
        super().setUp()
        self.write(f"{self.CAMERA}/Aerial.hpp", "")
        self.write(f"{self.CELLS}/Cell.hpp", "")
        self.write(f"{KIT}/Public/Nexum/GridRpg/KitIdentity.hpp", "")
        self.write(self.LIST, "Camera: Cells\nCells:\n")
        self.write(self.HERO, self.USES_CELLS + self.USES_CAMERA)

    def refusal(self, folder: str) -> str:
        area = folder.rpartition("/")[2]
        return (f"[architecture] {folder}: the other game (tests/architecture/OtherGame) does not use the area {area} of "
                "the kit: include a public header of the area there, and test it with the numbers of that game, in a "
                "case where the ones of MU would give another result (INV-03, P-0084)")

    def assert_findings(self, *expected: str) -> None:
        self.assertEqual([str(finding) for finding in architecture_check.run(self.root)], list(expected))

    def test_an_area_that_the_other_game_does_not_use_is_refused(self) -> None:
        """[0010-CA-05] Each area without a use is named, with its folder and with what to do."""
        self.assert_findings()
        self.write(self.HERO, self.USES_CELLS)
        self.assert_findings(self.refusal(self.CAMERA))
        self.write(self.HERO, '#include "Nexum/GridRpg/KitIdentity.hpp"\n')
        self.assert_findings(self.refusal(self.CAMERA), self.refusal(self.CELLS))

    def test_without_the_other_game_no_area_is_used(self) -> None:
        """[0010-CA-05] The check does not go quiet when the folder of the other game goes away."""
        (self.root / self.HERO).unlink()
        self.assert_findings(self.refusal(self.CAMERA), self.refusal(self.CELLS))

    def test_every_file_of_the_other_game_may_have_the_use(self) -> None:
        """[0010-CA-05] The code, the public header and the test of that game, however the include is written."""
        for file, written in (
            ("Private/Camera.cpp", self.USES_CAMERA),
            ("Public/OtherGame/OtherGame.hpp", "#pragma once\n\n#include <Nexum/GridRpg/Camera/Aerial.hpp>\n"),
            ("OtherGameTest.cpp", '  #  include "Nexum/GridRpg/Camera/Aerial.hpp"  // The camera.\n'),
            ("OtherGameTest.cpp", '/* The camera. */ #include "Nexum/GridRpg/Camera/Deep/Zoom.hpp"\n'),
            ("OtherGameTest.cpp", '#include "Nexum/GridRpg/Cells/../Camera/Aerial.hpp"\n'),
            ("OtherGameTest.cpp", f'#include "../../../{self.CAMERA}/Aerial.hpp"\n'),
        ):
            with self.subTest(file=file, written=written):
                self.write(self.HERO, self.USES_CELLS)
                use = self.write(f"{OTHER_GAME}/{file}", written)
                self.assert_findings()
                use.unlink()
                self.assert_findings(self.refusal(self.CAMERA))

    def test_a_header_with_a_similar_name_is_no_use(self) -> None:
        """[0010-CA-05] Only a public header in the folder of the area is a use of it."""
        self.write(f"{OTHER_GAME}/Private/Camera/Aerial.hpp", "")
        self.write(f"{KIT}/Private/Camera/Aerial.hpp", "")
        for header in ("Nexum/GridRpg/CameraPath/Aerial.hpp", "Nexum/GridRpg/Cam/Aerial.hpp", "Nexum/GridRpg/Camera.hpp",
                       "Nexum/GridRpg/Cells/Camera/Aerial.hpp", "Nexum/OtherKit/Camera/Aerial.hpp",
                       "Nexum/Camera/Aerial.hpp", "OtherGame/Camera/Aerial.hpp", "Camera/Aerial.hpp",
                       f"../../../../{KIT}/Private/Camera/Aerial.hpp"):
            with self.subTest(header=header):
                self.write(self.HERO, f'{self.USES_CELLS}#include "{header}"\n')
                self.assert_findings(self.refusal(self.CAMERA))

    def test_a_comment_or_a_text_is_no_use(self) -> None:
        """[0010-CA-05] A line that the compiler does not read as an include, and the name of the area alone."""
        include = self.USES_CAMERA.strip()
        for written in (f"// {include}", f"/* {include} */", f"/*\n{include}\n*/", f'const char* text = R"(\n{include}\n)";',
                        'const char* text = "#include <Nexum/GridRpg/Camera/Aerial.hpp>";',
                        'const char* text = "\\\n#include <Nexum/GridRpg/Camera/Aerial.hpp>";',
                        "nexum::gridrpg::AerialCamera camera;"):
            with self.subTest(written=written):
                self.write(self.HERO, f"{self.USES_CELLS}{written}\n")
                self.assert_findings(self.refusal(self.CAMERA))

    def test_a_use_anywhere_else_does_not_count(self) -> None:
        """[0010-CA-05] The other areas and the tests of the kit, a game of Games/, the other tests and another file."""
        self.write(self.HERO, self.USES_CELLS)
        for path in (f"{KIT}/Private/Cells/Cell.cpp", f"{KIT}/Tests/CameraTest.cpp", f"{OTHER_RPG}/Private/A.cpp",
                     "tests/architecture/OtherGameTest.cpp", "tests/architecture/OtherGameTools/A.cpp",
                     f"{OTHER_GAME}/notes.txt"):
            self.write(path, self.USES_CAMERA)
        self.write(self.LIST, "Camera:\nCells: Camera\n")
        self.assert_findings(self.refusal(self.CAMERA))

    def test_every_area_of_the_kit_needs_the_use_even_without_a_line(self) -> None:
        """[0010-CA-05] A private area, one missing from the list, and the only area of another kit, without a list."""
        self.write(self.LIST, "Camera: Cells\nCells:\nLight:\n")
        light = f"{KIT}/Private/Light"
        self.write(f"{light}/Grid.cpp", "")
        self.assert_findings(self.refusal(light))
        self.write(self.LIST, "Camera: Cells\nCells:\n")
        self.assert_findings(f"[architecture] {self.LIST}: line 2: the list ends without the area Light, which has files "
                             "in Private/Light: add a line for it (ADR 0053)", self.refusal(light))
        (self.root / light / "Grid.cpp").unlink()
        self.write("Kit/OtherKit/Public/Nexum/OtherKit/Camera/Aerial.hpp", "")
        self.assert_findings(self.refusal("Kit/OtherKit/Public/Nexum/OtherKit/Camera"))

    def test_only_the_areas_of_the_kit_need_the_use(self) -> None:
        """[0010-CA-05] The areas of a game are its own, and a declared area without files has its refusal already."""
        self.write(f"{OTHER_RPG}/Public/OtherRpg/Session/Epoch.hpp", "")
        self.write(f"{OTHER_RPG}/Private/World/View.cpp", "")
        self.write(f"{OTHER_RPG}/areas.txt", "Session:\nWorld:\n")
        self.assert_findings()
        self.write(self.LIST, "Camera: Cells\nCells:\nLight:\n")
        self.assert_findings(f"[architecture] {self.LIST}: line 3: the area Light does not exist: no file in "
                             "Public/Nexum/GridRpg/Light or Private/Light (ADR 0053)")


if __name__ == "__main__":
    unittest.main()
