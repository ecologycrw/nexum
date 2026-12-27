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
        MSVC commands, and -Werror, which .clang-tidy already does with WarningsAsErrors. [0009-CA-02] The -Wshadow of
        GCC is the -Wshadow-all of Clang, only in the analysis: the builds keep the option that both know."""
        module = (ROOT / "cmake" / "NexumModule.cmake").read_text(encoding="utf-8")
        line = next(line for line in module.splitlines() if "-Wall" in line)
        builds = set(re.findall(r"-W[\w-]+", line)) - {"-Wall", "-Werror"}
        self.assertIn("-Wshadow", builds)
        self.assertEqual(builds - {"-Wshadow"} | {"-Wshadow-all"}, set(dev.LINUX_WARNINGS))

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


def has_clang_tidy() -> bool:
    try:
        dev.find_llvm_tool("clang-tidy", dict(dev.os.environ))
    except dev.StepFailed:
        return False
    return True


@unittest.skipUnless(has_clang_tidy(), "this computer has no clang-tidy, and without it the analysis does not run")
class ShadowedFieldTests(unittest.TestCase):
    """The analysis itself, with the rules of the repository, on one small file. GCC refuses in the CI a parameter of a
    constructor with the name of a field, and the analysis has to refuse it before the push (P-0062)."""

    FILES = ("Engine/Core/Private/Shell.cpp", "Engine/Core/Tests/ShellTest.cpp")
    COMPILER = ("cl.exe", "/nologo", "/W4", "/c") if dev.IS_WINDOWS else ("clang++", "-c")

    def analyze(self, path: str, parameter: str) -> tuple[str, str]:
        """The step of verify on a file whose constructor has this parameter: why it failed, and what it shows."""
        shown = io.StringIO()
        failure = ""
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            (root / ".clang-tidy").write_bytes((ROOT / ".clang-tidy").read_bytes())
            source = root / path
            source.parent.mkdir(parents=True)
            source.write_text(f"struct Shell {{\n    explicit Shell(int {parameter}) : pixels({parameter}) {{}}\n"
                              "    int pixels;\n};\n", encoding="utf-8")
            builder = dev.Builder("default")
            builder.build = lambda kind="dev": None
            commands = root / "build" / builder.preset("dev") / "compile_commands.json"
            commands.parent.mkdir(parents=True)
            commands.write_text(json.dumps([{"directory": str(root), "file": str(source),
                                             "arguments": [*self.COMPILER, str(source)]}]), encoding="utf-8")
            with contextlib.redirect_stdout(shown), mock.patch.object(dev, "ROOT", root), \
                    mock.patch.object(dev, "build_environment", lambda: dict(dev.os.environ)), \
                    mock.patch.object(dev, "cpp_files", lambda folders, sources_only: [path]):
                try:
                    builder.tidy()
                except dev.StepFailed as refused:
                    failure = str(refused)
        return failure, shown.getvalue()

    def test_a_parameter_with_the_name_of_a_field_is_refused(self) -> None:
        """[0009-CA-02] In a source and in a test, and for no other reason."""
        for path in self.FILES:
            with self.subTest(path=path):
                failure, shown = self.analyze(path, "pixels")
                self.assertEqual(failure, "Static analysis found problems in 1 file(s).")
                self.assertEqual(re.findall(r"(?:error|warning): (.*)", shown),
                                 ["constructor parameter 'pixels' shadows the field 'pixels' of 'Shell' "
                                  "[clang-diagnostic-shadow-field-in-constructor,-warnings-as-errors]"])

    def test_the_same_constructor_with_another_name_is_accepted(self) -> None:
        """[0009-CA-02] The name alone makes the difference."""
        for path in self.FILES:
            with self.subTest(path=path):
                failure, shown = self.analyze(path, "wanted")
                self.assertEqual(failure, "", shown)
                self.assertIn("analyzed, no problems.", shown)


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


class OneTests(unittest.TestCase):
    """One target or one test, in the environment of the script (P-0072). CTest, CMake and Ninja answer from here."""

    TARGETS = "[1/1] All primary targets available:\n" + "\n".join([
        "Engine/Core/test: phony", "alpha_tests: phony", "alpha_tests.exe: phony", "alpha: phony", "Client: phony",
        "cache_writer: phony", "server_tests: phony", "C:/build/CMakeFiles/shaders: CUSTOM_COMMAND", "shaders: phony"])
    PASSED = "100% tests passed, 0 tests failed out of 1\n"

    @staticmethod
    def listed(name: str, *command: str, labels: tuple[str, ...] = ()) -> dict:
        """A test as "ctest --show-only=json-v1" writes it. The one of a program never compiled has no command."""
        properties = [{"name": "WORKING_DIRECTORY", "value": "C:/The Nexum/build"}]
        if labels:
            properties.append({"name": "LABELS", "value": list(labels)})
        return {"name": name, "properties": properties, **({"command": list(command)} if command else {})}

    def setUp(self) -> None:
        folder = "C:/The Nexum/build"
        self.tests = [
            self.listed("alpha_tests", f"{folder}/alpha_tests.exe"),
            self.listed("alpha_tests_direct3d12", f"{folder}/alpha_tests.exe"),
            self.listed("alpha_ends_at_once", "cmake", f"-DPROGRAM={folder}/alpha_tests.exe", "-P", "Check.cmake"),
            self.listed("client_cache_is_written", f"{folder}/cache_writer.exe", f"{folder}/cache"),
            self.listed("client_opens_a_map", "cmake", f"-DPROGRAM={folder}/Client.exe", "-DARGUMENTS=--map;a", "-P",
                        "Check.cmake"),
            self.listed("server_tests", labels=("server",)),
        ]
        # The tests that CTest adds to a selection, because they prepare something for it.
        self.fixtures = {"client_opens_a_map": "client_cache_is_written"}
        self.commands: list[tuple[list[str], dict[str, str]]] = []
        self.outputs: list[str] = []
        self.configured = True

    def ask(self, command, environment) -> str:
        if command[0] == "cmake":
            return self.TARGETS
        tests = self.tests
        if "--tests-regex" in command:
            chosen = [test["name"] for test in tests if re.search(command[-1], test["name"])]
            chosen += [self.fixtures[name] for name in chosen if name in self.fixtures]
            tests = [test for test in tests if test["name"] in chosen]
        return json.dumps({"tests": tests})

    def run_command(self, command, environment=None, capture=False) -> str:
        self.commands.append((list(command), dict(environment or {})))
        if command[0] != "ctest":
            return ""
        output = self.outputs.pop(0) if self.outputs else self.PASSED
        if "FAILED" in output:
            raise dev.StepFailed("Command failed with exit code 8: ctest")
        return output

    def one(self, *arguments: str, system: str = "windows") -> tuple[int, str]:
        """The command line, without compiling or running anything: the exit code and what it shows."""
        shown = io.StringIO()
        with tempfile.TemporaryDirectory() as folder, contextlib.redirect_stdout(shown), \
                contextlib.redirect_stderr(shown), \
                mock.patch.object(dev, "ROOT", Path(folder)), mock.patch.object(dev, "SYSTEM", system), \
                mock.patch.object(dev, "OUTPUT", dev.Output(summary=False)), \
                mock.patch.object(dev, "build_environment", lambda: {"PATH": "tools"}), \
                mock.patch.object(dev, "in_ci", lambda: False), \
                mock.patch.object(dev, "ask", self.ask), mock.patch.object(dev, "run", self.run_command):
            if self.configured:
                for kind in ("dev", "asan"):
                    ready = Path(folder) / "build" / f"{system}-{kind}" / "build.ninja"
                    ready.parent.mkdir(parents=True)
                    ready.touch()
            try:
                code = dev.main(["one", *arguments])
            except SystemExit as refused:
                code = refused.code
        return code, shown.getvalue()

    def lines(self) -> list[str]:
        return [" ".join(command) for command, _ in self.commands]

    def test_a_target_is_compiled_and_every_test_of_its_program_runs(self) -> None:
        """[0009-CA-01] Also the second run of the program and the script that starts it."""
        code, shown = self.one("alpha_tests")
        self.assertEqual(code, 0, shown)
        self.assertEqual(self.lines(), [
            "cmake --build --preset windows-dev --target alpha_tests",
            f"ctest --preset windows-dev --parallel {dev.TEST_JOBS} "
            "--tests-regex ^(alpha_tests|alpha_tests_direct3d12|alpha_ends_at_once)$",
        ])

    def test_the_failures_are_always_written_as_text(self) -> None:
        """[0009-CA-01] The variable that keeps the error windows of Windows closed, with every command."""
        self.one("alpha_tests")
        for command, environment in self.commands:
            with self.subTest(command=command):
                self.assertEqual(environment, {"PATH": "tools", "NEXUM_FAILURES_AS_TEXT": "1"})

    def test_one_test_of_ctest_compiles_the_programs_it_needs(self) -> None:
        """[0009-CA-01] Its own program and the one of the test that prepares something for it."""
        code, shown = self.one("client_opens_a_map")
        self.assertEqual(code, 0, shown)
        self.assertEqual(self.lines(), [
            "cmake --build --preset windows-dev --target Client cache_writer",
            f"ctest --preset windows-dev --parallel {dev.TEST_JOBS} --tests-regex ^(client_opens_a_map)$",
        ])

    def test_a_label_runs_its_tests_in_place_of_a_target(self) -> None:
        """[0009-CA-01] The program of this one was never compiled, so CTest lists it without a command."""
        code, shown = self.one("--label", "server")
        self.assertEqual(code, 0, shown)
        self.assertEqual(self.lines(), [
            "cmake --build --preset windows-dev --target server_tests",
            f"ctest --preset windows-dev --parallel {dev.TEST_JOBS} --tests-regex ^(server_tests)$",
        ])

    def test_sanitize_uses_the_build_with_the_sanitizers(self) -> None:
        """[0009-CA-01] And a system without them refuses it, instead of running the usual build."""
        code, shown = self.one("alpha_tests", "--sanitize")
        self.assertEqual(code, 0, shown)
        self.assertTrue(all("--preset windows-asan" in line for line in self.lines()), self.lines())
        self.commands.clear()
        code, shown = self.one("alpha_tests", "--sanitize", system="macos")
        self.assertEqual((code, self.commands), (1, []))
        self.assertIn("The sanitizers do not run with this system and compiler.", shown)

    def test_a_case_reaches_the_program_as_a_filter_of_doctest(self) -> None:
        """[0009-CA-01] Only the tests get it, never the build."""
        self.outputs = ["1: [doctest] test cases:   1 |   1 passed | 0 failed | 80 skipped\n" + self.PASSED]
        code, shown = self.one("alpha_tests", "--case", "copied, and skipped")
        self.assertEqual(code, 0, shown)
        (_, build), (command, environment) = self.commands
        self.assertNotIn(dev.TEST_CASE_VARIABLE, build)
        self.assertEqual(environment[dev.TEST_CASE_VARIABLE], r"*copied\, and skipped*")
        self.assertIn("--verbose", command)

    def test_the_filter_keeps_the_commas_and_the_backslashes_of_a_name(self) -> None:
        """[0009-CA-01] A comma separates two filters of doctest: with one, no case would run, with success."""
        self.assertEqual(dev.doctest_filter("a plain name"), "*a plain name*")
        self.assertEqual(dev.doctest_filter(r"C:\a, b"), r"*C:\\a\, b*")

    def test_the_main_function_of_the_tests_reads_the_variable_of_the_case(self) -> None:
        """[0009-CA-01] What it does with the variable is in nexum_test_main_takes_the_filter_of_the_environment."""
        source = (ROOT / "tests" / "support" / "DoctestMain.cpp").read_text(encoding="utf-8")
        self.assertIn(f'std::getenv("{dev.TEST_CASE_VARIABLE}")', source)

    def test_a_case_that_no_program_has_is_refused(self) -> None:
        """[0009-CA-01] doctest ends with success without running any case, and a program of seeds has no filter."""
        for output in ("1: [doctest] test cases: 0 | 0 passed | 0 failed | 81 skipped\n" + self.PASSED, self.PASSED):
            with self.subTest(output=output):
                self.outputs = [output]
                code, shown = self.one("alpha_tests", "--case", "a wall")
                self.assertEqual(code, 1)
                self.assertIn('No case ran: none has "a wall" in its name, or these tests are not programs of doctest.',
                              shown)

    def test_repeat_stops_at_the_first_failure_and_says_the_round(self) -> None:
        """[0009-CA-01] The rounds after it do not run."""
        self.outputs = [self.PASSED, self.PASSED, "1 - alpha_tests (FAILED)", self.PASSED]
        code, shown = self.one("alpha_tests", "--repeat", "5")
        self.assertEqual(code, 1)
        self.assertEqual(sum(1 for line in self.lines() if line.startswith("ctest")), 3)
        self.assertIn("Round 3 of 5 failed, and it was the last one to run.\nCommand failed with exit code 8", shown)

    def test_repeat_runs_every_round_and_compiles_once(self) -> None:
        """[0009-CA-01]"""
        code, shown = self.one("alpha_tests", "--repeat", "4")
        self.assertEqual(code, 0, shown)
        self.assertEqual([line.split()[0] for line in self.lines()], ["cmake", "ctest", "ctest", "ctest", "ctest"])
        self.assertIn("round 4 of 4", shown)

    def test_a_run_with_every_test_skipped_is_refused(self) -> None:
        """[0009-CA-01] Without the server, CTest ends with success; what prepared the test ran, and proves nothing."""
        skipped = "The following tests did not run:\n\t  6 - server_tests (Skipped)\n"
        self.outputs = [self.PASSED + skipped]
        code, shown = self.one("--label", "server")
        self.assertEqual(code, 1)
        self.assertIn("Every test was skipped, and a skipped test proves nothing.", shown)
        self.outputs = [self.PASSED + skipped.replace("server_tests", "alpha_tests_direct3d12")]
        code, shown = self.one("alpha_tests")
        self.assertEqual(code, 0, shown)

    def test_a_target_without_tests_says_that_nothing_was_tested(self) -> None:
        """[0009-CA-01] As the one that writes the shaders. A case or a repetition of it is refused."""
        code, shown = self.one("shaders")
        self.assertEqual((code, self.lines()), (0, ["cmake --build --preset windows-dev --target shaders"]))
        self.assertIn("shaders was compiled, and no test uses it: nothing was tested", shown)
        for option in (("--case", "a wall"), ("--repeat", "2")):
            with self.subTest(option=option):
                code, shown = self.one("shaders", *option)
                self.assertEqual(code, 1)
                self.assertIn("No test uses shaders, so there is nothing to choose or to repeat.", shown)

    def test_an_unknown_name_or_label_is_refused_with_the_known_ones(self) -> None:
        """[0009-CA-01]"""
        code, shown = self.one("alpha_test")
        self.assertEqual((code, self.commands), (1, []))
        self.assertIn("alpha_test is neither a target of this build nor a test of CTest. Similar names: alpha_tests",
                      shown)
        self.assertNotIn("alpha_tests.exe", shown)
        code, shown = self.one("--label", "servers")
        self.assertEqual((code, self.commands), (1, []))
        self.assertIn("No test has the label servers. The labels of this build: server.", shown)

    def test_only_a_folder_that_is_not_ready_is_configured(self) -> None:
        """[0009-CA-01] CMake notices a change of the CMakeLists.txt files by itself."""
        self.one("alpha_tests")
        self.assertNotIn("cmake --preset windows-dev", self.lines())
        self.commands.clear()
        self.configured = False
        self.one("alpha_tests")
        self.assertEqual(self.lines()[0], "cmake --preset windows-dev")

    def test_a_command_line_that_does_not_say_what_to_run_is_refused(self) -> None:
        """[0009-CA-01] Nothing runs."""
        for arguments, reason in (
            ((), "one takes one target or one test, or --label in place of it"),
            (("alpha_tests", "Client"), "one takes one target or one test, or --label in place of it"),
            (("alpha_tests", "--label", "server"), "one takes one target or one test, or --label in place of it"),
            (("alpha_tests", "--repeat", "0"), "--repeat takes a number from 1 up"),
        ):
            with self.subTest(arguments=arguments):
                code, shown = self.one(*arguments)
                self.assertEqual((code, self.commands), (2, []))
                self.assertIn(reason, shown)

    def test_the_target_can_come_after_the_options(self) -> None:
        """[0009-CA-01] An option before the target never hides it, whatever the version of Python."""
        code, shown = self.one("--repeat", "2", "alpha_tests")
        self.assertEqual(code, 0, shown)
        self.assertEqual(len(self.lines()), 3)

    def test_the_other_commands_refuse_the_options_of_this_one(self) -> None:
        """[0009-CA-01] "test --repeat 3" would run once, and look like three times."""
        for option in (("--case", "a wall"), ("--sanitize",), ("--repeat", "3"), ("--label", "server")):
            with self.subTest(option=option):
                shown = io.StringIO()
                with contextlib.redirect_stderr(shown), self.assertRaises(SystemExit) as refused, \
                        mock.patch.object(dev, "run_steps", lambda steps: self.fail("it ran")):
                    dev.main(["test", *option])
                self.assertEqual(refused.exception.code, 2)
                self.assertIn("--case, --sanitize, --repeat and --label are options of the command one",
                              shown.getvalue())


class EnvironmentTests(unittest.TestCase):
    def environment(self, own: dict[str, str], loaded: dict[str, str]) -> dict[str, str]:
        with mock.patch.dict(dev.os.environ, {"VCPKG_ROOT": "vcpkg", **own}, clear=True), \
                mock.patch.object(dev, "IS_WINDOWS", True), \
                mock.patch.object(dev.shutil, "which", lambda name, path=None: None), \
                mock.patch.object(dev, "load_visual_studio_environment", lambda: loaded):
            return dev.build_environment()

    def test_the_variables_of_the_tests_keep_their_accents(self) -> None:
        """[0009-CA-01] The output of cmd loses the accents, and the folder of the real files would not be found."""
        environment = self.environment({"NEXUM_REAL_DATA": "C:/Área/Data"},
                                       {"VCPKG_ROOT": "vcpkg", "NEXUM_REAL_DATA": "C:/\ufffdrea/Data", "INCLUDE": "x"})
        self.assertEqual(environment["NEXUM_REAL_DATA"], "C:/Área/Data")
        self.assertEqual(environment["INCLUDE"], "x")

    def test_a_filter_left_in_the_terminal_never_reaches_the_tests(self) -> None:
        """[0009-CA-01] The whole verify would run only a few cases, and pass."""
        left = {dev.TEST_CASE_VARIABLE: "*a wall*"}
        self.assertNotIn(dev.TEST_CASE_VARIABLE, self.environment(left, {"VCPKG_ROOT": "vcpkg", **left}))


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
