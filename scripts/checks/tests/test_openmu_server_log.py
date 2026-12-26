"""The reader of the log of the OpenMU test server sees every sign against a walk, and trusts no other log (CA-19 of
slice 9).

The logs here were written for these tests, with the format and the texts of the 0.10.1 image. The reader is
tests/integration/openmu/server_log.py, which openmu_muclient_walks runs against the real server.
"""
import contextlib
import importlib.util
import io
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

SCRIPT = Path(__file__).resolve().parents[3] / "tests" / "integration" / "openmu" / "server_log.py"


def load_script():
    spec = importlib.util.spec_from_file_location("server_log", SCRIPT)
    module = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = module  # the dataclass of the reader looks for its module there
    spec.loader.exec_module(module)
    return module


script = load_script()

PLAYER = "MUnique.OpenMU.GameLogic.Player"


def entry(level: str, text: str, source: str = PLAYER) -> str:
    return f"2026-12-26 18:43:28.106 +00:00 [{level}] [{source}] {text}\n"


CREATING = entry("Information", "Creating host...", "")
LISTENING = entry("Information", "Client Listener started, Port 44406", "MUnique.OpenMU.ConnectServer.ClientListener")
START = CREATING + entry("Information", "Host created", "") + LISTENING + entry("Information", "Finished starting")

FAR = entry("Warning", 'Client reported a walk position "106, 100" which is 6.0 tiles away from the server '
                       'position "100, 100", exceeding the allowed offset of 5.0. Keeping the server position.')
BLOCKED = entry("Warning", 'Client reported a walk position on blocked terrain ("106, 100"); keeping the server '
                           'position at "100, 100".')
STOPPED = entry("Warning", 'StopWalkAtAsync: Player reported it stopped at "106, 100", but it\'s standing at '
                           '"100, 100". Resynchronized the client.')
PACE = entry("Information", 'Walk pace observation for player "test0Dk": server-executed walk steps take at least '
                            "17000ms within the last 15000ms, exceeding the budget of 16000ms (including a tolerance "
                            "of 1000ms), overshoot 1000ms. Walk speed enforcement is disabled; movement is accepted.")
SPEED = entry("Information", 'Speedhack detected on walk for player "test0Dk": client position is 6.0 tiles away.')
ERROR = entry("Error", "The walk of the player failed.")
FATAL = entry("Fatal", "The host ended.", "")
OTHER = entry("Warning", "The bank of the castle is empty.", "MUnique.OpenMU.GameLogic.Castle")
UNKNOWN = entry("Alert", "A level that this reader does not know.")
QUIET = (entry("Information", "Raklion event started with 15 spider eggs.") +
         entry("Debug", 'WalkToAsync: Player is walking to "100, 113"') + entry("Verbose", "The walk goes on"))


class ServerLogTest(unittest.TestCase):
    def setUp(self) -> None:
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = Path(folder.name)

    def keep(self, name: str, content: str | bytes) -> str:
        path = self.folder / name
        path.write_bytes(content if isinstance(content, bytes) else content.encode("utf-8"))
        return str(path)

    def run_reader(self, *arguments: str) -> tuple[int, str]:
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            code = script.main(arguments)
        return code, output.getvalue()

    def check(self, log: str | bytes, before: str | None = None) -> tuple[int, str]:
        arguments = ["--log", self.keep("log.txt", log)]
        if before is not None:
            arguments += ["--after", self.keep("before.txt", before)]
        return self.run_reader(*arguments)

    def assert_proves_nothing(self, answer: tuple[int, str], reason: str) -> None:
        self.assertEqual(answer[0], 2, answer[1])
        self.assertTrue(answer[1].startswith("the log of the server proves nothing: "), answer[1])
        self.assertIn(reason, answer[1])

    def test_a_log_without_warnings_passes(self) -> None:
        """[0009-CA-19] Also with entries about walks of the levels that say nothing wrong."""
        self.assertEqual(self.check(START + QUIET),
                         (0, "the log of the server has nothing against the walk, in 7 entries\n"))

    def test_each_sign_against_a_walk_is_refused(self) -> None:
        """[0009-CA-19] Alone in a log, and shown whole."""
        for sign in (FAR, BLOCKED, STOPPED, PACE, SPEED, ERROR, FATAL, OTHER, UNKNOWN):
            with self.subTest(sign=sign):
                self.assertEqual(self.check(START + sign + QUIET),
                                 (1, f"the log of the server has 1 refused of 8 entries:\n  {sign}"))

    def test_every_refused_entry_is_counted_and_the_first_ones_are_shown(self) -> None:
        """[0009-CA-19] A long walk that goes wrong has too many lines to show."""
        code, text = self.check(START + FAR + QUIET + BLOCKED * 24)
        self.assertEqual(code, 1)
        lines = text.splitlines(keepends=True)
        self.assertEqual(lines[0], "the log of the server has 25 refused of 32 entries:\n")
        self.assertEqual(lines[1:], [f"  {FAR}"] + [f"  {BLOCKED}"] * 19 + ["  and 5 more lines\n"])

    def test_a_line_without_a_level_is_refused(self) -> None:
        """[0009-CA-19] The one of a program that crashed is below an entry that says nothing wrong, and the ones of
        an exception come with their entry."""
        crash = "Unhandled exception. System.InvalidOperationException: the walk\n   at the walker\n"
        code, text = self.check(START + QUIET + crash)
        self.assertEqual(code, 1)
        self.assertIn("1 refused of 7 entries", text)
        self.assertIn("  Unhandled exception. System.InvalidOperationException: the walk\n     at the walker\n", text)
        code, text = self.check(START + ERROR + "System.Exception: the walk\n" + QUIET)
        self.assertEqual((code, text), (1, "the log of the server has 1 refused of 8 entries:\n"
                                           f"  {ERROR}  System.Exception: the walk\n"))
        # Right after the log that was kept, where no entry is above it.
        code, text = self.check(START + crash, before=START)
        self.assertEqual(code, 1)
        self.assertIn("Unhandled exception", text)

    def test_a_log_without_the_start_of_the_server_proves_nothing(self) -> None:
        """[0009-CA-19] What is missing may be the warning."""
        no_first_line = 'does not begin with "Creating host..."'
        for log in ("", "\n", QUIET, START[len(CREATING):], "docker: no such container\n", "x\n" + START):
            with self.subTest(log=log):
                self.assert_proves_nothing(self.check(log), no_first_line)
        self.assert_proves_nothing(self.check(START.replace(LISTENING, "")),
                                   'does not have "Client Listener started, Port 44406"')
        # A warning does not make it the right log.
        self.assert_proves_nothing(self.check(QUIET + FAR), no_first_line)

    def test_only_what_came_after_the_log_that_was_kept_counts(self) -> None:
        """[0009-CA-19] So a wrong walk may come before the one that is checked."""
        self.assertEqual(self.check(START + FAR, before=START),
                         (1, f"the log of the server has 1 refused of 1 entries:\n  {FAR}"))
        self.assertEqual(self.check(START + FAR + QUIET, before=START + FAR),
                         (0, "the log of the server has nothing against the walk, in 3 entries\n"))
        self.assertEqual(self.check(START + FAR, before=START + FAR),
                         (0, "the log of the server has nothing against the walk, in 0 entries\n"))
        self.assertEqual(self.check(START + FAR + FAR, before=START + FAR)[0], 1)

    def test_a_server_that_started_again_proves_nothing(self) -> None:
        """[0009-CA-19] The log of before is gone, with what it had after the copy. Nor does a copy cut short."""
        self.assert_proves_nothing(self.check(START.replace("18:43", "18:59"), before=START), "started again")
        self.assert_proves_nothing(self.check(START, before=START + QUIET), "started again")
        self.assert_proves_nothing(self.check(START + FAR, before=(START + FAR)[:-1]), "started again")
        self.assert_proves_nothing(self.check(START + QUIET, before=QUIET), "does not begin with")
        self.assert_proves_nothing(self.check(START + QUIET, before=""), "does not begin with")

    def test_the_log_is_kept_whole_and_only_when_it_is_the_right_one(self) -> None:
        """[0009-CA-19] The copy is what --after reads later."""
        kept = self.folder / "kept.txt"
        self.assert_proves_nothing(self.run_reader("--log", self.keep("log.txt", QUIET), "--save", str(kept)),
                                   "does not begin with")
        self.assertFalse(kept.exists())
        code, text = self.run_reader("--log", self.keep("log.txt", START + FAR), "--save", str(kept))
        self.assertEqual((code, text), (0, "the log of the server so far was kept\n"))
        self.assertEqual(kept.read_bytes(), (START + FAR).encode("utf-8"))
        later = self.keep("log.txt", START + FAR + QUIET)
        self.assertEqual(self.run_reader("--log", later, "--after", str(kept))[0], 0)

    def test_a_file_as_windows_writes_it_reads_the_same(self) -> None:
        """[0009-CA-19] With a mark of UTF-8 and lines that end in CR LF."""
        content = b"\xef\xbb\xbf" + (START + FAR).replace("\n", "\r\n").encode("utf-8")
        self.assertEqual(self.check(content), (1, f"the log of the server has 1 refused of 5 entries:\n  {FAR}"))

    def test_a_file_that_is_not_there_proves_nothing(self) -> None:
        """[0009-CA-19] Neither the log nor the copy."""
        missing = str(self.folder / "missing.txt")
        self.assert_proves_nothing(self.run_reader("--log", missing), "could not read missing.txt")
        self.assert_proves_nothing(self.run_reader("--log", self.keep("log.txt", START), "--after", missing),
                                   "could not read missing.txt")

    def test_without_a_file_the_whole_log_comes_from_the_container(self) -> None:
        """[0009-CA-19] From the server of compose.yaml, without an option that leaves a part of the log out."""
        done = subprocess.CompletedProcess([], 0, stdout=(START + FAR).encode("utf-8"), stderr=b"")
        with mock.patch.object(script.subprocess, "run", return_value=done) as run:
            self.assertEqual(self.run_reader()[0], 1)
        self.assertEqual(run.call_args.args[0],
                         ["docker", "compose", "-f", str(SCRIPT.parent / "compose.yaml"), "logs", "--no-color",
                          "--no-log-prefix"])
        self.assertTrue((SCRIPT.parent / "compose.yaml").is_file())

    def test_a_docker_that_does_not_answer_proves_nothing(self) -> None:
        """[0009-CA-19] Whatever it had already written."""
        with mock.patch.object(script.subprocess, "run", side_effect=FileNotFoundError("docker")):
            self.assert_proves_nothing(self.run_reader(), "could not run docker")
        failed = subprocess.CompletedProcess([], 1, stdout=START.encode("utf-8"), stderr=b"the daemon is not running\n")
        with mock.patch.object(script.subprocess, "run", return_value=failed):
            self.assert_proves_nothing(self.run_reader(), "the daemon is not running")


if __name__ == "__main__":
    unittest.main()
