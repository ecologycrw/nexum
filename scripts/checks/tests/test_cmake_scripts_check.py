import unittest

from support import TempRepositoryTest

from nexum_checks import cli, cmake_scripts_check

VERSION = "cmake_minimum_required(VERSION 3.28)\n"
CALLER = "Engine/Core/Tests/CMakeLists.txt"
SCRIPT = "Engine/Core/Tests/CheckRun.cmake"
# Four lines: the command that follows them is on line 5.
HEADER = "# Runs the program and checks how it ended.\n#\n# cmake -DPROGRAM=<path> -P CheckRun.cmake\n\n"
BODY = 'execute_process(COMMAND "${PROGRAM}" RESULT_VARIABLE result)\n'
WRITER = "Engine/Render/WriteShader.cmake"


def runs(argument: str) -> str:
    """A test that runs a script with -P on the third of its three lines."""
    return f'add_test(NAME core_run\n    COMMAND "${{CMAKE_COMMAND}}" -DPROGRAM=program\n        -P {argument})\n'


class CMakeScriptsCheckTests(TempRepositoryTest):
    def setUp(self) -> None:
        super().setUp()
        self.write("CMakeLists.txt", VERSION + "project(Nexum LANGUAGES CXX)\nadd_subdirectory(Engine/Core)\n")
        self.write(CALLER, runs('"${CMAKE_CURRENT_SOURCE_DIR}/CheckRun.cmake"'))
        self.write(SCRIPT, HEADER + VERSION + BODY)

    def check(self) -> str:
        return self.messages(cmake_scripts_check.run(self.root))

    def refusal(self, script: str = SCRIPT, caller: str = CALLER, line: int = 3, version: str = "VERSION 3.28") -> str:
        return (f"[cmake-scripts] {script}: the script is run with -P ({caller}: line {line}), so its first command "
                f"must be cmake_minimum_required({version}), as in the top-level CMakeLists.txt: without it, CMake 3 "
                "reads the script with its oldest rules (P-0040)")

    def not_followed(self, argument: str, line: int = 3) -> str:
        return (f"[cmake-scripts] {CALLER}: line {line}: the script run with -P cannot be followed from '{argument}': "
                "name it by its path from ${CMAKE_CURRENT_SOURCE_DIR} or ${CMAKE_CURRENT_LIST_DIR}, or by a variable "
                "that a CMake file of the repository sets to such a path")

    def test_a_script_that_starts_with_the_version_passes(self) -> None:
        """[0005-CA-01] The comments above the version are not commands, and CMake does not tell the case of a command
        name apart."""
        for opening in (VERSION, "CMAKE_MINIMUM_REQUIRED(VERSION 3.28)\n", "cmake_minimum_required( VERSION\n  3.28 )\n"):
            with self.subTest(opening=opening):
                self.write(SCRIPT, HEADER + opening + BODY)
                self.assertEqual(self.check(), "")

    def test_a_script_without_the_version_is_refused(self) -> None:
        """[0005-CA-01] The error of slice 4: the script passed with the CMake 4 of Windows and failed with the CMake 3
        of the Linux CI."""
        self.write(SCRIPT, HEADER + BODY)
        self.assertEqual(self.check(), self.refusal())

    def test_the_version_after_another_command_is_refused(self) -> None:
        """[0005-CA-01] The commands above the version would still run with the oldest rules."""
        self.write(SCRIPT, HEADER + BODY + VERSION)
        self.assertEqual(self.check(), self.refusal())

    def test_another_version_is_refused(self) -> None:
        """[0005-CA-01] Only the version of the top-level CMakeLists.txt, as it is written there."""
        for opening in ("cmake_minimum_required(VERSION 3.20)\n", "cmake_minimum_required(VERSION 3.28...3.31)\n",
                        "cmake_minimum_required(VERSION 3.28 FATAL_ERROR)\n", "cmake_minimum_required()\n"):
            with self.subTest(opening=opening):
                self.write(SCRIPT, HEADER + opening + BODY)
                self.assertEqual(self.check(), self.refusal())

    def test_the_version_is_the_one_of_the_top_level_file(self) -> None:
        """[0005-CA-01] When the repository asks for a newer CMake, every script follows it."""
        self.write("CMakeLists.txt", "cmake_minimum_required(VERSION 3.30)\nproject(Nexum LANGUAGES CXX)\n")
        self.assertEqual(self.check(), self.refusal(version="VERSION 3.30"))
        self.write(SCRIPT, HEADER + "cmake_minimum_required(VERSION 3.30)\n" + BODY)
        self.assertEqual(self.check(), "")

    def test_a_version_in_a_comment_or_in_a_text_does_not_count(self) -> None:
        """[0005-CA-01] A line comment, a bracket comment and a quoted argument are not the command."""
        for opening in ("# cmake_minimum_required(VERSION 3.28)\n", "#[[\ncmake_minimum_required(VERSION 3.28)\n]]\n",
                        'message(STATUS "cmake_minimum_required(VERSION 3.28)")\n'):
            with self.subTest(opening=opening):
                self.write(SCRIPT, HEADER + opening + BODY)
                self.assertEqual(self.check(), self.refusal())

    def test_a_p_in_a_comment_or_in_a_text_runs_no_script(self) -> None:
        """[0005-CA-01] The usage line at the top of a script, a comment among the arguments of a command, and a message
        about -P name no script to look for."""
        self.write(CALLER, "# cmake -DPROGRAM=<path> -P Missing.cmake\n#[[ -P Missing.cmake ]]\n"
                           'message(STATUS "run it with -P Missing.cmake")\nset(USAGE [=[-P Missing.cmake]=])\n'
                           'add_test(NAME core_version\n    # not with -P Missing.cmake, which is only the usage\n'
                           '    #[[ nor with -P Missing.cmake ]] COMMAND "${CMAKE_COMMAND}" --version)\n')
        self.assertEqual(self.check(), "")

    def test_the_build_folders_are_not_read(self) -> None:
        """[0005-CA-01] CMake writes in the build folder its own files, with the -P of every test."""
        self.write("build/windows-dev/Engine/Core/Tests/CTestTestfile.cmake",
                   'add_test([=[core_run]=] "cmake" "-DPROGRAM=program" "-P" "Missing.cmake")\n')
        self.assertEqual(self.check(), "")

    def test_a_script_named_by_a_variable_of_another_file_is_followed(self) -> None:
        """[0005-CA-01] As the writer of the shaders, named by a variable set in Engine/Render/Shaders.cmake."""
        self.write("Engine/Render/Shaders.cmake",
                   'set(SHADER_WRITER "${CMAKE_CURRENT_LIST_DIR}/WriteShader.cmake")\n'
                   'add_custom_command(OUTPUT out.inc\n    COMMAND "${CMAKE_COMMAND}" -P "${SHADER_WRITER}")\n')
        self.write(WRITER, HEADER + BODY)
        self.assertEqual(self.check(), self.refusal(WRITER, "Engine/Render/Shaders.cmake", 3))

    def test_a_script_passed_on_with_d_is_followed(self) -> None:
        """[0005-CA-01] As the writer of the shaders, passed with -D to the script that compares the shaders, which runs
        it with -P."""
        self.write("Engine/Render/Shaders.cmake", 'set(SHADER_WRITER "${CMAKE_CURRENT_LIST_DIR}/WriteShader.cmake")\n')
        self.write(WRITER, HEADER + BODY)
        self.write("Engine/Render/Tests/CheckShaders.cmake",
                   HEADER + VERSION + 'execute_process(COMMAND "${CMAKE_COMMAND}" -P "${WRITER}")\n')
        for definition in ('"-DWRITER=${SHADER_WRITER}"', "-DWRITER:FILEPATH=${SHADER_WRITER}",
                           "-D WRITER=${SHADER_WRITER}"):
            with self.subTest(definition=definition):
                self.write("Engine/Render/Tests/CMakeLists.txt",
                           f'add_test(NAME render_shaders_match\n    COMMAND "${{CMAKE_COMMAND}}" {definition}\n'
                           '        -P "${CMAKE_CURRENT_SOURCE_DIR}/CheckShaders.cmake")\n')
                self.assertEqual(self.check(), self.refusal(WRITER, "Engine/Render/Tests/CheckShaders.cmake", 6))

    def test_every_script_a_variable_can_name_is_checked(self) -> None:
        """[0005-CA-01] A variable set in two folders may name either script."""
        self.write(CALLER, 'set(CHECK "${CMAKE_CURRENT_SOURCE_DIR}/CheckRun.cmake")\n' + runs('"${CHECK}"'))
        self.write("Engine/Time/Tests/CMakeLists.txt", 'set(CHECK "${CMAKE_CURRENT_SOURCE_DIR}/CheckClock.cmake")\n')
        self.write("Engine/Time/Tests/CheckClock.cmake", HEADER + BODY)
        self.assertEqual(self.check(), self.refusal("Engine/Time/Tests/CheckClock.cmake", line=4))

    def test_a_path_that_goes_up_a_folder_is_followed(self) -> None:
        """[0005-CA-01] As the check of the authoring mark, which the App runs from the Tests folder of the game."""
        self.write("Games/MuOnline/App/CMakeLists.txt", runs('"${CMAKE_CURRENT_SOURCE_DIR}/../Tests/CheckMark.cmake"'))
        self.write("Games/MuOnline/Tests/CheckMark.cmake", HEADER + BODY)
        self.assertEqual(self.check(), self.refusal("Games/MuOnline/Tests/CheckMark.cmake",
                                                    "Games/MuOnline/App/CMakeLists.txt"))

    def test_the_root_variables_are_the_repository(self) -> None:
        """[0005-CA-01] ${CMAKE_SOURCE_DIR} and ${PROJECT_SOURCE_DIR} are the root of the repository."""
        self.write(SCRIPT, HEADER + BODY)
        for variable in ("CMAKE_SOURCE_DIR", "PROJECT_SOURCE_DIR"):
            with self.subTest(variable=variable):
                self.write(CALLER, runs(f'"${{{variable}}}/{SCRIPT}"'))
                self.assertEqual(self.check(), self.refusal())

    def test_a_script_that_cannot_be_followed_is_refused(self) -> None:
        """[0005-CA-01] A script the check cannot find would escape it, so the -P itself is refused."""
        for argument in ("${SOMEWHERE}/CheckRun.cmake", "CheckRun.cmake", "$ENV{SCRIPTS}/CheckRun.cmake",
                         "${CMAKE_CURRENT_BINARY_DIR}/CheckRun.cmake", "$<TARGET_FILE_DIR:core>/CheckRun.cmake",
                         "$CACHE{SCRIPTS}/CheckRun.cmake", "${${KIND}_SCRIPT}"):
            with self.subTest(argument=argument):
                self.write(CALLER, runs(f'"{argument}"'))
                self.assertEqual(self.check(), self.not_followed(argument))

    def test_a_variable_that_leads_back_to_itself_is_refused(self) -> None:
        """[0005-CA-01] The check stops instead of following the variables forever."""
        self.write(CALLER, 'set(FIRST "${SECOND}")\nset(SECOND "${FIRST}")\n' + runs('"${FIRST}"'))
        self.assertEqual(self.check(), self.not_followed("${FIRST}", line=5))

    def test_a_script_that_is_not_a_file_of_the_repository_is_refused(self) -> None:
        """[0005-CA-01] A script that does not exist, and one outside the repository, which the check does not read."""
        argument = "${CMAKE_CURRENT_SOURCE_DIR}/Missing.cmake"
        self.write(CALLER, runs(f'"{argument}"'))
        self.assertEqual(self.check(), f"[cmake-scripts] {CALLER}: line 3: the script run with -P is not a file of the "
                                       f"repository: '{argument}'")

        inner = self.root / "inner"
        self.write("inner/CMakeLists.txt", VERSION)
        argument = "${CMAKE_SOURCE_DIR}/../Outside.cmake"
        self.write(f"inner/{CALLER}", runs(f'"{argument}"'))
        self.write("Outside.cmake", HEADER + VERSION + BODY)
        self.assertEqual(self.messages(cmake_scripts_check.run(inner)),
                         f"[cmake-scripts] {CALLER}: line 3: the script run with -P is not a file of the repository: "
                         f"'{argument}'")

    def test_a_script_run_twice_is_refused_once(self) -> None:
        """[0005-CA-01] The refusal names the first -P that runs the script."""
        self.write(CALLER, runs('"${CMAKE_CURRENT_SOURCE_DIR}/CheckRun.cmake"') * 2)
        self.write(SCRIPT, HEADER + BODY)
        self.assertEqual(self.check(), self.refusal())

    def test_the_top_level_file_must_start_with_the_version(self) -> None:
        """[0005-CA-01] It is the version every script repeats."""
        self.write("CMakeLists.txt", "project(Nexum LANGUAGES CXX)\n" + VERSION)
        self.assertEqual(self.check(), "[cmake-scripts] CMakeLists.txt: the file must start with "
                                       "cmake_minimum_required(VERSION ...), which every script run with -P repeats")

    def test_the_check_runs_with_the_others(self) -> None:
        """[0005-CA-01] The verify runs every check of the command line (scripts/checks/run.py all)."""
        self.assertIs(cli.CHECKS["cmake-scripts"], cmake_scripts_check.run)


if __name__ == "__main__":
    unittest.main()
