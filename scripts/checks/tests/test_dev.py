import contextlib
import importlib.util
import io
import json
import re
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

import support  # noqa: F401

ROOT = Path(__file__).resolve().parents[3]


def load_dev():
    spec = importlib.util.spec_from_file_location("nexum_dev", ROOT / "scripts" / "dev.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


dev = load_dev()


class PresetTests(unittest.TestCase):
    def configure_presets(self) -> set[str]:
        presets = json.loads((ROOT / "CMakePresets.json").read_text(encoding="utf-8"))
        return {preset["name"] for preset in presets["configurePresets"] if not preset.get("hidden")}

    def test_each_system_gets_its_own_presets(self) -> None:
        self.assertEqual(dev.system_name("Windows"), "windows")
        self.assertEqual(dev.system_name("Linux"), "linux")
        self.assertEqual(dev.system_name("Darwin"), "macos")

    def test_every_preset_the_script_asks_for_exists(self) -> None:
        existing = self.configure_presets()
        wanted = {dev.preset_name(system, "default", kind)
                  for system in ("windows", "linux", "macos") for kind in ("dev", "release")}
        wanted |= {dev.preset_name(system, "default", "asan") for system in ("windows", "linux")
                   if dev.has_sanitizers(system, "default")}
        wanted.add(dev.preset_name("linux", "gcc", "dev"))
        self.assertEqual(wanted - existing, set())

    def test_every_preset_has_a_build_and_a_test_preset(self) -> None:
        presets = json.loads((ROOT / "CMakePresets.json").read_text(encoding="utf-8"))
        for kind in ("buildPresets", "testPresets"):
            with self.subTest(kind=kind):
                names = {preset["name"] for preset in presets[kind] if not preset.get("hidden")}
                self.assertEqual(self.configure_presets() - names, set())

    def test_the_player_presets_turn_the_authoring_mode_off(self) -> None:
        presets = json.loads((ROOT / "CMakePresets.json").read_text(encoding="utf-8"))
        player = next(preset for preset in presets["configurePresets"] if preset["name"] == "player")
        self.assertEqual(player["cacheVariables"]["NEXUM_AUTHORING"], "OFF")
        self.assertEqual(player["cacheVariables"]["CMAKE_BUILD_TYPE"], "Release")
        for system in ("windows", "linux", "macos"):
            release = next(preset for preset in presets["configurePresets"] if preset["name"] == f"{system}-release")
            self.assertIn("player", release["inherits"])

    def test_gcc_is_used_only_on_linux_for_the_dev_build(self) -> None:
        self.assertEqual(dev.preset_name("linux", "gcc", "dev"), "linux-gcc-dev")
        for system, kind in (("windows", "dev"), ("macos", "dev"), ("linux", "asan"), ("linux", "release")):
            with self.subTest(system=system, kind=kind):
                with self.assertRaises(dev.StepFailed) as refused:
                    dev.preset_name(system, "gcc", kind)
                self.assertEqual(str(refused.exception),
                                 "GCC is used only on Linux, for the dev build (CMakePresets.json).")

    def test_the_sanitizers_run_only_where_they_have_a_preset(self) -> None:
        self.assertTrue(dev.has_sanitizers("windows", "default"))
        self.assertTrue(dev.has_sanitizers("linux", "default"))
        self.assertFalse(dev.has_sanitizers("macos", "default"))
        self.assertFalse(dev.has_sanitizers("linux", "gcc"))

    def test_vcpkg_does_not_print_its_usage_notes(self) -> None:
        presets = json.loads((ROOT / "CMakePresets.json").read_text(encoding="utf-8"))
        base = next(preset for preset in presets["configurePresets"] if preset["name"] == "base")
        self.assertIn("--no-print-usage", base["cacheVariables"]["VCPKG_INSTALL_OPTIONS"])


class SummaryTests(unittest.TestCase):
    def setUp(self) -> None:
        self.folder = tempfile.TemporaryDirectory()
        self.addCleanup(self.folder.cleanup)
        self.log = Path(self.folder.name) / "dev-last.log"
        self.previous = dev.OUTPUT
        dev.OUTPUT = dev.Output(summary=True, log=self.log)
        self.addCleanup(setattr, dev, "OUTPUT", self.previous)

    def run_python(self, code: str) -> str:
        shown = io.StringIO()
        with contextlib.redirect_stdout(shown):
            dev.run([sys.executable, "-c", code])
        return shown.getvalue()

    def test_the_summary_keeps_the_numbers_of_each_kind_of_step(self) -> None:
        text = "\n".join([
            "-- Running vcpkg install", "[1/3] Building CXX object a.obj", "[3/3] Linking CXX executable a.exe",
            "      Start  1: core", " 1/2 Test  #1: core .... Passed", "100% tests passed, 0 tests failed out of 2",
            "Ran 160 tests in 7.156s", "guard-bash tests: 98 of 98 passed.", "OK: docs, terms",
            "a.cpp(3): warning C4100: unreferenced parameter",
        ])
        self.assertEqual(dev.summarize(text), [
            "100% tests passed, 0 tests failed out of 2", "Ran 160 tests in 7.156s",
            "guard-bash tests: 98 of 98 passed.", "OK: docs, terms", "compiled: 3 build step(s)",
            "1 line(s) with a warning: see build/dev-last.log",
        ])

    def test_a_command_that_passes_shows_only_its_numbers_and_saves_the_rest(self) -> None:
        shown = self.run_python("print('noise line'); print('100% tests passed, 0 tests failed out of 4')")
        self.assertEqual(shown, "  100% tests passed, 0 tests failed out of 4\n")
        self.assertIn("noise line", self.log.read_text(encoding="utf-8"))

    def test_a_command_that_fails_is_shown_in_full(self) -> None:
        shown = io.StringIO()
        code = "import sys; print('first line'); print('a.cpp(9): error C2065: undeclared', file=sys.stderr); sys.exit(3)"
        with contextlib.redirect_stdout(shown), self.assertRaises(dev.StepFailed) as failure:
            dev.run([sys.executable, "-c", code])
        self.assertIn("first line", shown.getvalue())
        self.assertIn("error C2065", shown.getvalue())
        self.assertIn("exit code 3", str(failure.exception))

    def test_the_log_holds_every_command_of_one_run(self) -> None:
        self.run_python("print('one')")
        self.run_python("print('two')")
        log = self.log.read_text(encoding="utf-8")
        self.assertIn("one", log)
        self.assertIn("two", log)

    def test_each_kind_of_build_is_configured_once(self) -> None:
        builder = dev.Builder("default")
        configured = []
        builder.configure = lambda kind="dev": (configured.append(kind), builder.configured.add(kind))
        builder.configure_once("dev")
        builder.configure_once("dev")
        builder.configure_once("release")
        self.assertEqual(configured, ["dev", "release"])


class TidyTests(unittest.TestCase):
    SOURCE = "Engine/Core/Private/Log.cpp"
    TESTS = ("Engine/Core/Tests/LogTest.cpp", "Games/MuOnline/Tests/ViewerTest.cpp", "tests/support/DoctestMain.cpp")

    @staticmethod
    def checks_of(command: list[str]) -> str:
        return next(argument for argument in command if argument.startswith("--checks="))

    def test_a_source_gets_the_rules_and_the_compiler_warnings_of_linux(self) -> None:
        """[0005-CA-01] The rules of .clang-tidy stay, and the compiler warnings are added to them."""
        command = dev.tidy_command("clang-tidy", Path("build"), self.SOURCE)
        self.assertEqual(self.checks_of(command), "--checks=clang-diagnostic-*")
        for option in dev.LINUX_WARNINGS:
            self.assertIn(f"--extra-arg={option}", command)
        self.assertNotIn("--extra-arg=-Wall", command)
        self.assertEqual(command[-1], self.SOURCE)

    def test_a_test_gets_only_the_compiler_warnings(self) -> None:
        """[0005-CA-01] The tests of each module and the shared ones get the warnings, without the other rules."""
        for path in self.TESTS:
            with self.subTest(path=path):
                command = dev.tidy_command("clang-tidy", Path("build"), path)
                self.assertEqual(self.checks_of(command),
                                 "--checks=-*,clang-diagnostic-*,misc-unconventional-assign-operator")
                for option in dev.LINUX_WARNINGS:
                    self.assertIn(f"--extra-arg={option}", command)

    def test_the_rule_kept_on_in_the_tests_is_a_rule_of_the_sources(self) -> None:
        """[0005-CA-01] The one rule that keeps clang-tidy running on the tests is not a new rule."""
        rules = [rule for rule in dev.TEST_CHECKS.split(",") if rule not in ("-*", "clang-diagnostic-*")]
        configured = (ROOT / ".clang-tidy").read_text(encoding="utf-8")
        self.assertEqual(len(rules), 1)
        self.assertRegex(configured, rf"(?m)^\s*{re.escape(rules[0])},?$")

    def test_the_warnings_are_those_of_the_linux_build(self) -> None:
        """[0005-CA-01] The options of cmake/NexumModule.cmake, without -Wall, which clang-tidy reads as /Wall with the
        MSVC commands, and -Werror, which .clang-tidy already does with WarningsAsErrors."""
        module = (ROOT / "cmake" / "NexumModule.cmake").read_text(encoding="utf-8")
        line = next(line for line in module.splitlines() if "-Wall" in line)
        self.assertEqual(set(re.findall(r"-W[\w-]+", line)) - {"-Wall", "-Werror"}, set(dev.LINUX_WARNINGS))

    def test_every_folder_with_cpp_files_is_analyzed(self) -> None:
        """[0005-CA-01] A C++ file outside the analyzed folders would escape the warnings."""
        listed = subprocess.run(
            ["git", "ls-files", "--", "*.cpp", "*.hpp"], cwd=ROOT, capture_output=True, text=True, check=True,
            env=dev.without_git_variables(dict(dev.os.environ)),
        ).stdout.splitlines()
        self.assertEqual({path.split("/", 1)[0] for path in listed} - set(dev.TIDY_FOLDERS), set())

    def test_the_headers_of_every_analyzed_folder_are_analyzed(self) -> None:
        """[0005-CA-01] A warning in a header, such as one of tests/support, also counts."""
        configured = (ROOT / ".clang-tidy").read_text(encoding="utf-8")
        header_filter = re.search(r"^HeaderFilterRegex: '(.*)'$", configured, re.MULTILINE).group(1)
        for folder in dev.TIDY_FOLDERS:
            with self.subTest(folder=folder):
                self.assertRegex(f"C:\\Nexum\\{folder}\\Public\\A.hpp", header_filter)
                self.assertRegex(f"/home/dev/nexum/{folder}/Public/A.hpp", header_filter)

    def test_only_the_tests_folders_hold_tests(self) -> None:
        self.assertTrue(all(dev.is_test_file(path) for path in self.TESTS))
        self.assertFalse(dev.is_test_file(self.SOURCE))
        self.assertFalse(dev.is_test_file("Games/MuOnline/Tools/MuImport/Private/Tests.cpp"))


class ParallelTests(unittest.TestCase):
    """The test programs at the same time on a developer's computer, and one at a time in the CI (P-0060)."""

    def test_only_a_developer_computer_runs_tests_at_the_same_time(self) -> None:
        self.assertEqual(dev.ctest_command("windows-dev", ci=False),
                         ["ctest", "--preset", "windows-dev", "--parallel", str(dev.TEST_JOBS)])
        self.assertEqual(dev.ctest_command("windows-dev", ci=True), ["ctest", "--preset", "windows-dev"])

    def test_a_seed_draws_the_order_only_on_a_developer_computer(self) -> None:
        """P-0061: the CI keeps the usual order."""
        self.assertEqual(dev.ctest_command("windows-dev", ci=False, seed=7),
                         ["ctest", "--preset", "windows-dev", "--parallel", str(dev.TEST_JOBS),
                          "--schedule-random", "--schedule-random-seed", "7"])
        self.assertEqual(dev.ctest_command("windows-dev", ci=True, seed=7), ["ctest", "--preset", "windows-dev"])

    def run_tests(self, builder, ci: bool, draws: bool) -> tuple[str, list[str]]:
        """What the test step shows, and its CTest command, without building or running anything."""
        commands: list[list[str]] = []
        shown = io.StringIO()
        builder.build = lambda kind="dev": None
        with contextlib.redirect_stdout(shown), \
                mock.patch.object(dev, "build_environment", lambda: {}), \
                mock.patch.object(dev, "in_ci", lambda: ci), \
                mock.patch.object(dev, "can_draw_the_order", lambda environment: draws), \
                mock.patch.object(dev, "run", lambda command, environment=None: commands.append(command)):
            builder.test("asan")
        self.assertEqual(len(commands), 1)
        return shown.getvalue(), commands[0]

    def test_the_seed_is_shown_with_the_command_that_repeats_it(self) -> None:
        """P-0061: a failure that depends on the order can be investigated."""
        builder = dev.Builder("default")
        shown, command = self.run_tests(builder, ci=False, draws=True)
        self.assertEqual(command[-1], str(builder.seed))
        self.assertIn(f"seed {builder.seed} (the same order again: dev.py --seed {builder.seed} sanitize)", shown)
        repeated, again = self.run_tests(dev.Builder("default", builder.seed), ci=False, draws=True)
        self.assertEqual((repeated, again), (shown, command))

    def test_an_order_that_could_not_be_repeated_is_not_drawn(self) -> None:
        for ci, draws in ((True, True), (False, False)):
            with self.subTest(ci=ci, draws=draws):
                shown, command = self.run_tests(dev.Builder("default"), ci, draws)
                self.assertEqual(shown, "")
                self.assertNotIn("--schedule-random", command)

    def test_each_command_that_repeats_an_order_exists(self) -> None:
        source = (ROOT / "scripts" / "dev.py").read_text(encoding="utf-8")
        for command in dev.KIND_COMMANDS.values():
            self.assertRegex(source, rf'"{command}": builder\.')

    def test_the_programs_that_limit_a_time_run_alone(self) -> None:
        for path, program in (("Engine/Assets/Tests", "nexum_assets_loading_tests"),
                              ("Engine/Platform/Tests", "nexum_platform_tests")):
            with self.subTest(program=program):
                text = (ROOT / path / "CMakeLists.txt").read_text(encoding="utf-8")
                self.assertRegex(text, rf"set_tests_properties\({program} PROPERTIES\s+RUN_SERIAL TRUE")


class VerifiedContentTests(unittest.TestCase):
    """The commit right after a verify does not prove the same content again; any difference runs everything (P-0060)."""

    def setUp(self) -> None:
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name) / "repository"
        self.root.mkdir()
        self.record = Path(folder.name) / "build" / "verified-content.txt"
        self.git("init", "--quiet")
        self.write("a.cpp", "int a;\n")
        self.write(".gitignore", "build/\n")

    def git(self, *arguments: str) -> str:
        return subprocess.run(["git", *arguments], cwd=self.root, capture_output=True, text=True, check=True,
                              env=dev.without_git_variables(dict(dev.os.environ))).stdout

    def write(self, name: str, text: str) -> None:
        path = self.root / name
        path.parent.mkdir(exist_ok=True)
        path.write_text(text, encoding="utf-8", newline="\n")

    def tree(self) -> str | None:
        return dev.content_tree(self.root)

    def verify(self, result: int = 0, during=lambda: None) -> int:
        def run_all() -> int:
            during()
            return result
        return dev.verified_whole(run_all, self.tree, self.record)

    def verified(self) -> bool:
        return dev.already_verified(self.tree, self.record)

    def test_without_a_verify_nothing_is_verified(self) -> None:
        self.assertFalse(self.verified())

    def test_the_same_content_is_verified_also_after_it_is_staged(self) -> None:
        self.assertEqual(self.verify(), 0)
        self.assertTrue(self.verified())
        self.git("add", "a.cpp")
        self.assertTrue(self.verified())

    def test_any_difference_is_not_verified(self) -> None:
        changes = {
            "a changed file": lambda: self.write("a.cpp", "int b;\n"),
            "a new file": lambda: self.write("new.md", "text\n"),
            "a removed file": lambda: (self.root / "a.cpp").unlink(),
        }
        for name, change in changes.items():
            with self.subTest(change=name):
                self.write("a.cpp", "int a;\n")
                (self.root / "new.md").unlink(missing_ok=True)
                self.verify()
                self.assertTrue(self.verified())
                change()
                self.assertFalse(self.verified())

    def test_an_ignored_file_is_not_content(self) -> None:
        self.verify()
        self.write("build/a.obj", "x")
        self.assertTrue(self.verified())

    def test_a_verify_that_fails_removes_the_record_of_the_one_before(self) -> None:
        self.verify()
        self.assertEqual(self.verify(result=1), 1)
        self.assertFalse(self.verified())

    def test_a_file_that_changes_during_the_verify_leaves_no_record(self) -> None:
        self.assertEqual(self.verify(during=lambda: self.write("a.cpp", "int c;\n")), 0)
        self.assertFalse(self.record.exists())

    def test_the_index_of_the_repository_does_not_change(self) -> None:
        self.verify()
        self.assertEqual(self.git("diff", "--cached", "--name-only"), "")

    def test_a_folder_without_git_is_never_verified(self) -> None:
        self.assertEqual(dev.verified_whole(lambda: 0, lambda: None, self.record), 0)
        self.assertFalse(dev.already_verified(lambda: None, self.record))

    def test_quick_runs_everything_without_a_verify_and_only_the_checks_after_one(self) -> None:
        builder = dev.Builder("default")
        self.assertEqual([name for name, _ in dev.quick_steps(builder)],
                         ["Formatting", "Build and tests", "Repository checks", "Tests of the checks and hooks"])
        self.assertEqual([name for name, _ in dev.quick_steps(builder, verified=True)], ["Repository checks"])
        names = [name for name, _ in dev.verify_steps(builder)]
        self.assertTrue(all(name in names for name, _ in dev.quick_steps(builder)))


if __name__ == "__main__":
    unittest.main()
