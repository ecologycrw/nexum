"""The fixed values of the test of the digest of the state come from their script (P-0022, CA-06 of slice 9).

Games/MuOnline/Tests/StateDigestTest.cpp keeps the values, and state_digest_values.py, beside it, computes them from the
description of the format. This file names none of them, so a new version of the digest changes only those two.
"""
import importlib.util
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

FOLDER = Path(__file__).resolve().parents[3] / "Games" / "MuOnline" / "Tests"
SCRIPT = FOLDER / "state_digest_values.py"
FIXED_VALUE = re.compile(r"^constexpr std::uint64_t (k\w*Digest) = 0x([0-9A-F]{16})ULL;$", re.MULTILINE)


def load_script():
    spec = importlib.util.spec_from_file_location("state_digest_values", SCRIPT)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


script = load_script()


def fixed_values() -> dict[str, int]:
    text = (FOLDER / "StateDigestTest.cpp").read_text(encoding="utf-8")
    return {name: int(value, 16) for name, value in FIXED_VALUE.findall(text)}


class StateDigestValuesTests(unittest.TestCase):
    def test_the_values_of_the_test_are_the_ones_of_the_script(self) -> None:
        """[0009-CA-06] All of them, by their names, and no other."""
        fixed = fixed_values()
        self.assertTrue(fixed, "StateDigestTest.cpp has no fixed value in the form this test reads")
        self.assertEqual({name: f"0x{value:016X}" for name, value in fixed.items()},
                         {name: f"0x{value:016X}" for name, value in script.values().items()})

    def test_the_script_computes_them_alone(self) -> None:
        """[0009-CA-06] In an empty folder, without the repository, and without the values written in it."""
        with tempfile.TemporaryDirectory() as folder:
            alone = Path(shutil.copy(SCRIPT, folder))
            result = subprocess.run([sys.executable, "-I", str(alone)], cwd=folder, capture_output=True, text=True,
                                    check=False)
        self.assertEqual((result.returncode, result.stderr), (0, ""))
        self.assertEqual(result.stdout.splitlines(),
                         [f"{name} = 0x{value:016X}" for name, value in fixed_values().items()])
        text = SCRIPT.read_text(encoding="utf-8").upper()
        for name, value in fixed_values().items():
            self.assertNotIn(f"{value:X}", text, f"{name} is written in the script, instead of computed")

    def test_its_hash_gives_the_published_values(self) -> None:
        """Three test vectors of the 64-bit FNV-1a in the FNV document of the IETF (draft-eastlake-fnv)."""
        self.assertEqual(script.fnv1a(b""), 0xCBF29CE484222325)
        self.assertEqual(script.fnv1a(b"a"), 0xAF63DC4C8601EC8C)
        self.assertEqual(script.fnv1a(b"foobar"), 0x85944171F73967E8)

    def test_a_number_that_the_format_does_not_have_is_refused(self) -> None:
        """A name written wrong in the scene would count as a zero, in another place."""
        with self.assertRaisesRegex(ValueError, "^the format has no helth$"):
            script.pack(script.HERO, {"helth": 1, "map": 2})


if __name__ == "__main__":
    unittest.main()
