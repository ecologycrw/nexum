import unittest

from support import TempRepositoryTest

from nexum_checks import terms_check

ORIGINAL_FORMATS = ("bmd", "ozj", "ozt", "ozb", "encterrain", "mapfiledecrypt", "buxconvert")


class TermsCheckTests(TempRepositoryTest):
    def setUp(self) -> None:
        super().setUp()
        self.write(
            terms_check.TERMS_FILE,
            "# comment\nacmegame\nacme town\nsecretformat ; forbidden: Engine/*, Kit/*, Games/*\n"
            "openformat ; forbidden: Engine/*, Kit/*, Games/* ; allowed: Games/<Game>/Tools\n",
        )

    def refusal(self, where: str, term: str) -> str:
        return f"[terms] {where}: line 1: the term '{term}' is not allowed here (INV-03, INV-08)"

    def messages_of(self, findings: list) -> list[str]:
        return [str(finding) for finding in findings]

    def test_a_term_of_the_game_is_refused_in_the_engine_and_in_the_kit(self) -> None:
        for path in ("Engine/Core/Private/A.cpp", "Kit/GridRpg/Public/Nexum/GridRpg/A.hpp", "Engine/Core/CMakeLists.txt",
                     "Kit/GridRpg/Tests/ATest.cpp", "tests/architecture/OtherGame/A.cpp"):
            with self.subTest(path=path):
                self.write(path, "// reads files of AcmeGame\n")
                self.assert_refused(terms_check.run(self.root), path)

    def test_a_term_of_the_game_is_allowed_in_the_game_module_the_tools_and_the_docs(self) -> None:
        for path in ("Games/AcmeGame/Private/A.cpp", "Tools/Importer/Private/A.cpp", "docs/VISION.md", "README.md",
                     "scripts/checks/a.py", "tests/hooks/a.py"):
            self.write(path, "AcmeGame and Acme Town\n")
        self.assertEqual(terms_check.run(self.root), [])

    def test_a_term_with_its_own_folders_is_refused_only_there(self) -> None:
        self.write("Games/AcmeGame/Private/A.cpp", "// secretformat\n")
        self.assert_refused(terms_check.run(self.root), "Games/AcmeGame/Private/A.cpp")

    def test_a_term_with_its_own_folders_is_allowed_everywhere_else(self) -> None:
        self.write("Tools/Importer/Private/A.cpp", "// reads secretformat\n")
        self.write("docs/VISION.md", "secretformat\n")
        self.assertEqual(terms_check.run(self.root), [])

    def test_a_term_allowed_in_the_tools_of_each_game_is_allowed_there(self) -> None:
        """[0003-CA-01] The exception frees the term in Games/<Game>/Tools/, sources, tests and CMake alike."""
        for path in ("Games/AcmeGame/Tools/Importer/Private/Formats/A.cpp", "Games/AcmeGame/Tools/Importer/Tests/ATest.cpp",
                     "Games/AcmeGame/Tools/Importer/CMakeLists.txt", "Games/OtherGame/Tools/Packer/Public/A.hpp"):
            self.write(path, "// reads openformat\n")
        self.assertEqual(terms_check.run(self.root), [])

    def test_a_term_allowed_in_the_tools_of_each_game_is_refused_in_the_rest_of_the_game(self) -> None:
        """[0003-CA-01] Only that exact folder: Private/Tools/, tools/ or ToolsExtra/ keep the rules of the game."""
        for path in ("Games/AcmeGame/Private/Tools/A.cpp", "Games/AcmeGame/Private/Tools/Importer/A.cpp",
                     "Games/AcmeGame/App/Tools/A.cpp", "Games/AcmeGame/tools/Importer/A.cpp",
                     "Games/AcmeGame/ToolsExtra/A.cpp", "Games/Tools/A.cpp", "Games/AcmeGame/Private/A.cpp",
                     "Engine/Core/Tools/A.cpp", "Kit/GridRpg/Tools/A.cpp"):
            with self.subTest(path=path):
                self.write(path, "// reads openformat\n")
                self.assertEqual(self.messages_of(terms_check.run(self.root)), [self.refusal(path, "openformat")])
                (self.root / path).unlink()

    def test_a_term_without_the_exception_is_still_refused_in_the_tools_of_each_game(self) -> None:
        """[0003-CA-01] The other words do not change."""
        path = "Games/AcmeGame/Tools/Importer/Private/A.cpp"
        self.write(path, "// reads secretformat\n")
        self.assertEqual(self.messages_of(terms_check.run(self.root)), [self.refusal(path, "secretformat")])

    def test_an_exception_that_cannot_be_read_is_reported(self) -> None:
        """[0003-CA-01] The only exception is the exact folder of the tools of each game."""
        cases = (
            ("x ; forbidden: Games/* ; allowed: Games/*/Tools", "the only folder after 'allowed:' is Games/<Game>/Tools"),
            ("x ; forbidden: Games/* ; allowed:", "the only folder after 'allowed:' is Games/<Game>/Tools"),
            ("x ; forbidden: Games/* ; Games/<Game>/Tools", "after the second ';' write 'allowed: Games/<Game>/Tools'"),
            ("x ; allowed: Games/<Game>/Tools", "after ';' write 'forbidden: folder, folder'"),
            ("x ; forbidden: Games/* ; allowed: Games/<Game>/Tools ; y", "a line has at most two ';'"),
        )
        for line, expected in cases:
            with self.subTest(line=line):
                self.write(terms_check.TERMS_FILE, line + "\n")
                self.assertEqual(self.messages_of(terms_check.run(self.root)),
                                 [f"[terms] {terms_check.TERMS_FILE}: line 1: {expected} (in '{line}')"])

    def test_terms_of_two_words_are_found(self) -> None:
        self.write("Engine/Core/Private/A.cpp", "// welcome to Acme  Town\n// welcome to acme town\n")
        self.assert_refused(terms_check.run(self.root), "line 2")

    def test_only_whole_words_count(self) -> None:
        self.write("Engine/Core/Private/A.cpp", "// acmegames and myacmegame are other words\n")
        self.assertEqual(terms_check.run(self.root), [])

    def test_binary_files_are_skipped(self) -> None:
        self.write("Engine/Core/Private/placeholder.txt", "")
        (self.root / "Engine" / "Core" / "asset.bin").write_bytes(b"\0acmegame")
        self.assertEqual(terms_check.run(self.root), [])

    def test_a_line_that_cannot_be_read_is_reported(self) -> None:
        self.write(terms_check.TERMS_FILE, "acmegame ; Engine/*\n")
        self.assert_refused(terms_check.run(self.root), "forbidden: folder")

    def test_a_missing_terms_file_is_reported(self) -> None:
        (self.root / terms_check.TERMS_FILE).unlink()
        self.assert_refused(terms_check.run(self.root), "the terms file is missing")


class BinarySpellingTests(TempRepositoryTest):
    """[0004-CA-01] The binary spelling of a hexadecimal term, and the list of exceptions (P-0031)."""

    CODE = "Engine/Core/Private/A.cpp"

    def setUp(self) -> None:
        super().setUp()
        self.write(terms_check.TERMS_FILE, "acmegame\n0xc2\n0xc4\nsecretformat ; forbidden: Engine/*, Games/*\n")

    def binary_refusal(self, where: str, line: int, term: str, written: str) -> str:
        return (f"[terms] {where}: line {line}: the term '{term}' is not allowed here, not even written in binary "
                f"({written}); a use with another meaning needs an exception in {terms_check.EXCEPTIONS_FILE} "
                "(INV-03, INV-08)")

    def exceptions(self, *lines: str) -> None:
        self.write(terms_check.EXCEPTIONS_FILE, "# comment\n\n" + "".join(line + "\n" for line in lines))

    def messages_of(self, findings: list) -> list[str]:
        return [str(finding) for finding in findings]

    def test_the_binary_spelling_is_refused_in_the_engine_and_in_the_kit(self) -> None:
        """[0004-CA-01] With or without separators, leading zeros or a suffix, in any letter case."""
        for path in (self.CODE, "Kit/GridRpg/Tests/ATest.cpp", "tests/architecture/OtherGame/A.cpp"):
            for written in ("0b1100'0010", "0b11000010", "0B1100'0010", "0b0'1100'0010", "0b1100_0010",
                            "0b0000'1100'0010"):
                with self.subTest(path=path, written=written):
                    self.write(path, f"// first\nconstexpr auto kLead = {written}u;\n")
                    self.assertEqual(self.messages_of(terms_check.run(self.root)),
                                     [self.binary_refusal(path, 2, "0xc2", written)])
                    (self.root / path).unlink()

    def test_other_numbers_other_folders_and_other_terms_are_allowed(self) -> None:
        """[0004-CA-01] Only the value of a hexadecimal term counts, and only where the term is forbidden."""
        self.write(self.CODE, "auto a = 0b1100'0011; auto b = 0b1100'0101; auto c = 0b1; auto d = x0b1100'0010;\n")
        self.write("Games/AcmeGame/Private/A.cpp", "auto lead = 0b1100'0010;\n")
        self.write("Tools/Importer/Private/A.cpp", "auto lead = 0b1100'0010;\n")
        self.write("docs/VISION.md", "0b1100'0010\n")
        self.assertEqual(terms_check.run(self.root), [])

    def test_each_term_is_refused_once_per_file_at_its_first_line(self) -> None:
        """[0004-CA-01] Like the other terms: the first place of each term, in the order of the lines."""
        self.write(self.CODE, "// none\nauto a = 0b1100'0100;\nauto b = 0b1100'0010;\nauto c = 0b1100'0100;\n")
        self.assertEqual(self.messages_of(terms_check.run(self.root)),
                         [self.binary_refusal(self.CODE, 2, "0xc4", "0b1100'0100"),
                          self.binary_refusal(self.CODE, 3, "0xc2", "0b1100'0010")])

    def test_an_exception_frees_only_its_term_on_its_line_of_its_file(self) -> None:
        """[0004-CA-01] Another line, another term on the same line and another file stay refused."""
        self.exceptions(f"{self.CODE}:2 ; 0xc2 ; the lead byte of a two-byte character")
        content = "auto a = 0b1100'0010;\nauto b = 0b1100'0010, c = 0b1100'0100;\nauto d = 0b1100'0010;\n"
        other = "Engine/Core/Private/B.cpp"
        self.write(self.CODE, content)
        self.write(other, content)
        self.assertEqual(sorted(self.messages_of(terms_check.run(self.root))),
                         [self.binary_refusal(self.CODE, 1, "0xc2", "0b1100'0010"),
                          self.binary_refusal(self.CODE, 2, "0xc4", "0b1100'0100"),
                          self.binary_refusal(other, 1, "0xc2", "0b1100'0010"),
                          self.binary_refusal(other, 2, "0xc4", "0b1100'0100")])

    def test_an_exception_frees_every_binary_spelling_of_its_line(self) -> None:
        """[0004-CA-01] Two uses on the excepted line pass, and nothing is left to refuse."""
        self.exceptions(f"{self.CODE}:1 ; 0xc2 ; two lead bytes")
        self.write(self.CODE, "auto a = 0b1100'0010, b = 0b11000010;\n")
        self.assertEqual(terms_check.run(self.root), [])

    def test_the_hexadecimal_spelling_stays_refused_on_an_excepted_line(self) -> None:
        """[0004-CA-01] The exception is only for the binary spelling."""
        self.exceptions(f"{self.CODE}:1 ; 0xc2 ; the lead byte of a two-byte character")
        self.write(self.CODE, "auto a = 0b1100'0010, b = 0xC2;\n")
        self.assertEqual(self.messages_of(terms_check.run(self.root)),
                         [f"[terms] {self.CODE}: line 1: the term '0xc2' is not allowed here (INV-03, INV-08)"])

    def test_an_exception_that_matches_nothing_is_refused(self) -> None:
        """[0004-CA-01] An old line number, a file outside the red line, a missing file or only the hexadecimal."""
        self.write(self.CODE, "// moved\nauto a = 0b1100'0010;\nauto b = 0xC4;\n")
        self.write("Games/AcmeGame/Private/A.cpp", "auto lead = 0b1100'0010;\n")
        cases = (
            f"{self.CODE}:1 ; 0xc2 ; the line moved",
            f"{self.CODE}:2 ; 0xc4 ; another term",
            f"{self.CODE}:3 ; 0xc4 ; only the hexadecimal",
            "Games/AcmeGame/Private/A.cpp:1 ; 0xc2 ; not in the red line",
            "Engine/Core/Private/Missing.cpp:1 ; 0xc2 ; no file",
        )
        for line in cases:
            with self.subTest(line=line):
                self.exceptions(line)
                where = line.split(" ; ")[0]
                term = line.split(" ; ")[1]
                self.assertIn(f"[terms] {terms_check.EXCEPTIONS_FILE}: line 3: the exception matches nothing: "
                              f"{where} has no '{term}' written in binary; remove it or fix its line",
                              self.messages_of(terms_check.run(self.root)))

    def test_an_exception_that_cannot_be_read_is_reported(self) -> None:
        """[0004-CA-01] Each exception names the place, a hexadecimal term of the list and the reason."""
        layout = "write 'path:line ; term ; reason'"
        cases = (
            (f"{self.CODE}:2 ; 0xc2", layout),
            (f"{self.CODE}:2 ; 0xc2 ; a ; b", layout),
            (f"{self.CODE} ; 0xc2 ; reason", layout),
            (f"{self.CODE}:x ; 0xc2 ; reason", layout),
            (f"{self.CODE}:0 ; 0xc2 ; reason", layout),
            (":2 ; 0xc2 ; reason", layout),
            (f"{self.CODE}:2 ; acmegame ; reason",
             f"'acmegame' is not a hexadecimal term of {terms_check.TERMS_FILE}"),
            (f"{self.CODE}:2 ; 0xc5 ; reason", f"'0xc5' is not a hexadecimal term of {terms_check.TERMS_FILE}"),
            (f"{self.CODE}:2 ; 0xc2 ;  ", "the reason is missing"),
        )
        self.write(self.CODE, "// none\nauto a = 0b1100'0010;\n")
        for line, expected in cases:
            with self.subTest(line=line):
                self.exceptions(line)
                self.assertIn(f"[terms] {terms_check.EXCEPTIONS_FILE}: line 3: {expected} (in '{line.strip()}')",
                              self.messages_of(terms_check.run(self.root)))

    def test_the_same_exception_twice_is_reported(self) -> None:
        """[0004-CA-01] One place, one line of the list."""
        self.write(self.CODE, "auto a = 0b1100'0010;\n")
        self.exceptions(f"{self.CODE}:1 ; 0xc2 ; first", f"{self.CODE}:1 ; 0xC2 ; second")
        self.assertEqual(self.messages_of(terms_check.run(self.root)),
                         [f"[terms] {terms_check.EXCEPTIONS_FILE}: line 4: the same exception is on line 3 "
                          f"(in '{self.CODE}:1 ; 0xC2 ; second')"])


class RealTermsTests(TempRepositoryTest):
    """The real list of the repository: the red line of the Nexum (INV-03 and INV-08)."""

    def setUp(self) -> None:
        super().setUp()
        real = support_root() / terms_check.TERMS_FILE
        self.write(terms_check.TERMS_FILE, real.read_text(encoding="utf-8"))

    def test_the_namespace_and_the_maps_of_the_game_are_refused_in_the_engine(self) -> None:
        for code in ("namespace mu {}", "// Lorencia at noon", "// the Dark Knight", "auto key = 0xC3;"):
            with self.subTest(code=code):
                self.write("Engine/Render/Private/A.cpp", code + "\n")
                self.assert_refused(terms_check.run(self.root), "Engine/Render/Private/A.cpp")

    def test_the_packet_headers_written_in_binary_are_refused_in_the_engine(self) -> None:
        """[0004-CA-01] A new use outside the list is refused, as in hexadecimal (P-0031)."""
        for value, term in ((0xC1, "0xc1"), (0xC2, "0xc2"), (0xC3, "0xc3"), (0xC4, "0xc4")):
            written = f"0b{value >> 4:04b}'{value & 0xF:04b}"
            with self.subTest(term=term):
                self.write("Engine/Net/Private/A.cpp", f"constexpr auto kHeader = {written};\n")
                self.assertEqual([str(finding) for finding in terms_check.run(self.root)],
                                 [f"[terms] Engine/Net/Private/A.cpp: line 1: the term '{term}' is not allowed here, "
                                  f"not even written in binary ({written}); a use with another meaning needs an "
                                  f"exception in {terms_check.EXCEPTIONS_FILE} (INV-03, INV-08)"])

    def test_the_real_exceptions_are_todays_three_uses_each_with_a_reason(self) -> None:
        """[0004-CA-01] The list has today's three uses, all in the tests of the engine (P-0031).

        Slice 3 started it with five; the two of Engine/Assets/Private/Text.cpp left in slice 5, when the texts of
        the cache started checking UTF-8 with Engine/Core and the control characters by their number.
        """
        real = support_root() / terms_check.EXCEPTIONS_FILE
        terms, _ = terms_check.load_terms(support_root())
        exceptions, problems = terms_check.load_exceptions(real.read_text(encoding="utf-8"), terms)
        self.assertEqual(problems, [])
        self.assertEqual(sorted((exception.path, exception.term) for exception in exceptions),
                         [("Engine/Assets/Tests/CacheIndexTest.cpp", "0xc4"),
                          ("Engine/Assets/Tests/ModelTest.cpp", "0xc2"), ("Engine/Assets/Tests/ModelTest.cpp", "0xc3")])
        self.assertTrue(all(exception.reason for exception in exceptions))

    def test_words_that_only_contain_the_name_are_allowed(self) -> None:
        self.write("Engine/Core/Private/A.cpp", "std::mutex mutex; // mutable, multiply\n")
        self.assertEqual(terms_check.run(self.root), [])

    def test_the_original_formats_are_refused_in_the_game_module(self) -> None:
        self.write("Games/MuOnline/Private/A.cpp", "// opens the .bmd file\n")
        self.assert_refused(terms_check.run(self.root), "the term 'bmd'")

    def test_the_original_formats_are_refused_outside_the_tools_of_each_game(self) -> None:
        """[0003-CA-01] The game, the engine and the kit still never name an original format (INV-08)."""
        for path in ("Games/MuOnline/Private/Tools/A.cpp", "Games/MuOnline/App/Private/A.cpp",
                     "Games/MuOnline/tools/MuImport/A.cpp", "Engine/Assets/Private/A.cpp", "Kit/GridRpg/Private/A.cpp"):
            for term in ORIGINAL_FORMATS:
                with self.subTest(path=path, term=term):
                    self.write(path, f"// {term}\n")
                    self.assertEqual([str(finding) for finding in terms_check.run(self.root)],
                                     [f"[terms] {path}: line 1: the term '{term}' is not allowed here (INV-03, INV-08)"])
                    (self.root / path).unlink()

    def test_the_original_formats_are_allowed_in_the_tools(self) -> None:
        self.write("Tools/Importer/Private/A.cpp", "// reads the .bmd and .ozj files of the user\n")
        self.assertEqual(terms_check.run(self.root), [])

    def test_the_original_formats_are_allowed_in_the_tools_of_each_game(self) -> None:
        """[0003-CA-01] The importer of the game lives in Games/MuOnline/Tools/ (ADR 0043)."""
        self.write("Games/MuOnline/Tools/MuImport/Private/Formats/Model/A.cpp", f"// {' '.join(ORIGINAL_FORMATS)}\n")
        self.write("Games/MuOnline/Tools/MuImport/Tests/ATest.cpp", "// a .bmd, an .OZJ and an .OZT of our own\n")
        self.assertEqual(terms_check.run(self.root), [])

    def test_the_game_module_may_name_the_game(self) -> None:
        self.write("Games/MuOnline/Private/A.cpp", "namespace mu { /* Lorencia */ }\n")
        self.assertEqual(terms_check.run(self.root), [])


def support_root():
    from pathlib import Path

    return Path(__file__).resolve().parents[3]


if __name__ == "__main__":
    unittest.main()
