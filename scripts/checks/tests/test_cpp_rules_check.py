import unittest

from support import TempRepositoryTest

from nexum_checks import cpp_rules_check

ALLOCATION_COUNTER = "tests/architecture/frame_allocations"


class CppRulesTests(TempRepositoryTest):
    def findings_for(self, code: str, path: str = "Engine/Core/Private/A.cpp") -> list:
        self.write(path, code)
        return cpp_rules_check.run(self.root)

    def test_loose_new_is_refused(self) -> None:
        self.assert_refused(self.findings_for("int* a = new int(1);\n"), "'new' is forbidden")

    def test_including_the_standard_header_new_is_allowed(self) -> None:
        self.assertEqual(self.findings_for("#include <new>\n#  include<new>\n"), [])

    def test_placement_new_is_still_refused_after_including_new(self) -> None:
        self.assert_refused(self.findings_for("#include <new>\nauto a = new (where) int(1);\n"), "line 2")

    def test_loose_delete_is_refused(self) -> None:
        self.assert_refused(self.findings_for("void f(int* a) { delete a; }\n"), "'delete' is forbidden")

    def test_array_delete_is_refused(self) -> None:
        self.assert_refused(self.findings_for("void f(int* a) { delete[] a; }\n"), "'delete' is forbidden")

    def test_deleted_functions_are_allowed(self) -> None:
        self.assertEqual(self.findings_for("struct A { A(const A&) = delete; A& operator=(A&&) =\n delete; };\n"), [])

    def test_manual_memory_is_refused(self) -> None:
        for call in ("malloc(4)", "std::calloc(1, 4)", "realloc(p, 4)", "free(p)"):
            with self.subTest(call=call):
                self.assert_refused(self.findings_for(f"auto a = {call};\n"), "manual memory")

    def test_functions_of_other_libraries_with_similar_names_are_allowed(self) -> None:
        self.assertEqual(self.findings_for("void f() { SDL_free(p); release_free(p); }\n"), [])

    def test_unbounded_string_functions_are_refused(self) -> None:
        for call in ("strcpy(a, b)", "sprintf(a, b)", "std::strcat(a, b)", "scanf(a)"):
            with self.subTest(call=call):
                self.assert_refused(self.findings_for(f"void f() {{ {call}; }}\n"), "C string functions")

    def test_the_system_rand_is_refused_everywhere(self) -> None:
        for path in ("Engine/Core/Private/A.cpp", "Engine/Platform/Private/A.cpp", "Games/MuOnline/Private/A.cpp",
                     "Tools/PacketGen/Private/A.cpp", "Games/MuOnline/Tools/MuImport/Private/A.cpp",
                     "tests/architecture/OtherGame/A.cpp"):
            for code in ("rand()", "std::srand(1)"):
                with self.subTest(path=path, code=code):
                    self.assert_refused(self.findings_for(f"void f() {{ {code}; }}\n", path), "INV-07")

    def test_random_device_is_allowed_only_in_the_platform_module(self) -> None:
        code = "void f() { std::random_device device; }\n"
        self.assertEqual(self.findings_for(code, "Engine/Platform/Private/A.cpp"), [])
        self.assert_refused(self.findings_for(code, "Kit/GridRpg/Private/A.cpp"), "INV-07")

    def test_system_clocks_are_refused_outside_time_and_tools(self) -> None:
        for path in ("Engine/Core/Private/A.cpp", "Engine/Platform/Private/A.cpp"):
            for code in ("std::chrono::steady_clock::now()", "std::chrono::system_clock::now()"):
                with self.subTest(path=path, code=code):
                    self.assert_refused(self.findings_for(f"void f() {{ {code}; }}\n", path), "INV-05")
                    (self.root / path).unlink()

    def test_time_and_tools_may_read_the_system_clock(self) -> None:
        code = "auto Now() { return std::chrono::steady_clock::now(); }\n"
        for path in ("Engine/Time/Private/A.cpp", "Tools/PacketGen/Private/A.cpp"):
            with self.subTest(path=path):
                self.assertEqual(self.findings_for(code, path), [])
                (self.root / path).unlink()

    def test_the_tools_of_each_game_may_read_the_system_clock(self) -> None:
        """[0003-CA-01] The rules of the tools hold in Games/<Game>/Tools/ too (ADR 0043)."""
        code = (
            "auto Now() { return std::chrono::steady_clock::now(); }\n"
            "auto Day() { return std::chrono::system_clock::now(); }\n"
        )
        for path in ("Games/MuOnline/Tools/MuImport/Private/App/A.cpp", "Games/MuOnline/Tools/MuImport/Tests/ATest.cpp",
                     "Games/OtherGame/Tools/Packer/Public/Packer/A.hpp"):
            with self.subTest(path=path):
                self.assertEqual(self.findings_for(code, path), [])
                (self.root / path).unlink()

    def test_the_rest_of_the_game_cannot_read_the_system_clock(self) -> None:
        """[0003-CA-01] Only that exact folder: the game and look-alike folders keep the engine's clocks (INV-05)."""
        code = "auto Now() { return std::chrono::steady_clock::now(); }\n"
        for path in ("Games/MuOnline/Private/A.cpp", "Games/MuOnline/Private/Tools/A.cpp",
                     "Games/MuOnline/App/Tools/A.cpp", "Games/MuOnline/tools/MuImport/A.cpp",
                     "Games/MuOnline/ToolsExtra/A.cpp", "Games/Tools/A.cpp"):
            with self.subTest(path=path):
                self.assertEqual(self.messages_for(code, path),
                                 [f"[cpp-rules] {path}: line 1: time must come from the engine's clocks (INV-05)"])
                (self.root / path).unlink()

    def test_the_tests_of_the_time_module_cannot_read_the_system_clock(self) -> None:
        code = "auto Now() { return std::chrono::steady_clock::now(); }\n"
        self.assert_refused(self.findings_for(code, "Engine/Time/Tests/ATest.cpp"), "INV-05")

    def test_reinterpreting_bytes_is_refused(self) -> None:
        for path in ("Engine/Core/Private/A.cpp", "Games/MuOnline/Private/A.cpp", "Tools/PacketGen/Private/A.cpp",
                     "Games/MuOnline/Tools/MuImport/Private/A.cpp"):
            with self.subTest(path=path):
                self.assert_refused(self.findings_for("auto p = reinterpret_cast<const H*>(bytes);\n", path), "INV-12")

    def test_throwing_is_refused_in_the_runtime(self) -> None:
        for path in ("Engine/Core/Private/A.cpp", "Kit/GridRpg/Private/A.cpp", "Games/MuOnline/Private/A.cpp",
                     "Engine/Core/Tests/ATest.cpp"):
            with self.subTest(path=path):
                self.assert_refused(self.findings_for("void f() { throw 1; }\n", path), "INV-14")

    def test_offline_tools_and_the_tests_folder_may_throw(self) -> None:
        for path in ("Tools/PacketGen/Private/A.cpp", "tests/support/A.cpp"):
            with self.subTest(path=path):
                self.assertEqual(self.findings_for("void f() { throw 1; }\n", path), [])
                (self.root / path).unlink()

    def test_the_tools_of_each_game_may_throw(self) -> None:
        """[0003-CA-01] Exceptions are allowed in Games/<Game>/Tools/, which never enters the player build (INV-14)."""
        for path in ("Games/MuOnline/Tools/MuImport/Private/Formats/Model/A.cpp",
                     "Games/MuOnline/Tools/MuImport/Tests/ATest.cpp", "Games/OtherGame/Tools/Packer/Private/A.cpp"):
            with self.subTest(path=path):
                self.assertEqual(self.findings_for("void f() { throw 1; }\n", path), [])
                (self.root / path).unlink()

    def test_the_rest_of_the_game_cannot_throw(self) -> None:
        """[0003-CA-01] Only that exact folder: the game and look-alike folders keep returning a Result (INV-14)."""
        for path in ("Games/MuOnline/App/Private/Main.cpp", "Games/MuOnline/Private/Tools/A.cpp",
                     "Games/MuOnline/tools/MuImport/A.cpp", "Games/MuOnline/ToolsExtra/A.cpp", "Games/Tools/A.cpp",
                     "Engine/Core/Tools/A.cpp"):
            with self.subTest(path=path):
                self.assertEqual(self.messages_for("void f() { throw 1; }\n", path),
                                 [f"[cpp-rules] {path}: line 1: exceptions never leave a runtime module: "
                                  "return a Result (INV-14)"])
                (self.root / path).unlink()

    def test_comments_and_strings_are_ignored(self) -> None:
        code = '// new delete malloc(1) throw\n/* strcpy(a, b) */\nauto a = "new delete free(p)";\nauto b = R"x(rand())x";\n'
        self.assertEqual(self.findings_for(code), [])

    def test_the_line_of_the_problem_is_reported(self) -> None:
        self.assert_refused(self.findings_for("// first\n\nint* a = new int(1);\n"), "line 3")

    def test_rules_also_apply_to_programs_and_tests(self) -> None:
        for path in ("Games/MuOnline/App/Private/Main.cpp", "Engine/Core/Tests/ATest.cpp",
                     "Kit/GridRpg/Private/A.cpp", "tests/architecture/ATest.cpp", "Tools/PacketGen/Private/A.cpp",
                     "Games/MuOnline/Tools/MuImport/Private/A.cpp"):
            with self.subTest(path=path):
                self.assert_refused(self.findings_for("int* a = new int(1);\n", path), "'new' is forbidden")

    def test_the_sanitizer_canaries_are_exempt(self) -> None:
        self.assertEqual(self.findings_for("int* a = new int(1);\n", "tests/architecture/sanitizer_canary/A.cpp"), [])

    def test_the_allocation_counter_may_replace_the_allocation_functions(self) -> None:
        code = (
            "void* operator new(std::size_t size) { return std::malloc(size); }\n"
            "void operator delete(void* pointer) noexcept { std::free(pointer); }\n"
        )
        self.assertEqual(self.findings_for(code, f"{ALLOCATION_COUNTER}/AllocationCounter.cpp"), [])

    def test_the_allocation_counter_follows_every_other_rule(self) -> None:
        cases = (
            ("void f() { strcpy(a, b); }\n", "C string functions"),
            ("auto a = rand();\n", "INV-07"),
            ("auto a = std::chrono::steady_clock::now();\n", "INV-05"),
            ("auto p = reinterpret_cast<const H*>(bytes);\n", "INV-12"),
        )
        for code, expected in cases:
            with self.subTest(code=code):
                self.assert_refused(self.findings_for(code, f"{ALLOCATION_COUNTER}/AllocationCounter.cpp"), expected)

    def messages_for(self, code: str, path: str = "Engine/Core/Private/A.cpp") -> list[str]:
        return [str(finding) for finding in self.findings_for(code, path)]

    def test_a_nolint_that_names_the_check_and_has_the_reason_above_is_allowed(self) -> None:
        code = (
            "// SDL calls the first function with no data of its own.\n"
            "// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)\n"
            "Launch* current = nullptr;\n"
            "/* The table follows the spec,\n"
            "   in its order. */\n"
            "// NOLINTBEGIN(readability-magic-numbers, cppcoreguidelines-avoid-magic-numbers)\n"
            "constexpr int kTable[] = {7, 9};\n"
            "// NOLINTEND(readability-magic-numbers, cppcoreguidelines-avoid-magic-numbers)\n"
            "// The library calls back with this signature.\n"
            "void f(int* p); // NOLINT(readability-non-const-parameter)\n"
        )
        self.assertEqual(self.findings_for(code), [])

    def test_a_nolint_that_does_not_name_each_check_is_refused(self) -> None:
        expected = ("[cpp-rules] Engine/Core/Private/A.cpp: line 2: a NOLINT must name in parentheses each check "
                    "it turns off, without '*'")
        for marker in ("NOLINT", "NOLINTNEXTLINE", "NOLINTBEGIN", "NOLINT()", "NOLINTNEXTLINE( )",
                       "NOLINTBEGIN(*)", "NOLINT(google-*)", "NOLINT(misc-a,)"):
            with self.subTest(marker=marker):
                self.assertEqual(self.messages_for(f"// The reason.\n// {marker}\nint a = 1;\n"), [expected])

    def test_a_nolint_without_a_reason_on_the_line_above_is_refused(self) -> None:
        cases = (
            ("int a = 1;\n// NOLINTNEXTLINE(misc-check)\nint b = 2;\n", 2),
            ("\n// NOLINTNEXTLINE(misc-check)\nint b = 2;\n", 2),
            ("//\n// NOLINTNEXTLINE(misc-check)\nint b = 2;\n", 2),
            ("// NOLINTNEXTLINE(misc-check)\nint b = 2;\n", 1),
            ("int a = 1;\nint b = 2; // NOLINT(misc-check)\n", 2),
            ("*pointer = 1;\n// NOLINTNEXTLINE(misc-check)\nint b = 2;\n", 2),
            ("// The reason.\n// NOLINTNEXTLINE(misc-a)\n// NOLINTNEXTLINE(misc-b)\nint b = 2;\n", 3),
        )
        for code, line in cases:
            with self.subTest(code=code):
                self.assertEqual(self.messages_for(code), [
                    f"[cpp-rules] Engine/Core/Private/A.cpp: line {line}: a NOLINT needs a comment with the "
                    "reason on the line above"])

    def test_the_end_of_a_nolint_block_needs_no_reason(self) -> None:
        self.assertEqual(self.findings_for("int a = 1;\n// NOLINTEND(misc-check)\n"), [])

    def test_the_nolint_rule_applies_in_every_scanned_folder(self) -> None:
        for path in ("Kit/GridRpg/Private/A.cpp", "Games/MuOnline/Tests/ATest.cpp", "Tools/PacketGen/Tests/A.hpp",
                     "tests/architecture/ATest.cpp", f"{ALLOCATION_COUNTER}/AllocationCounter.cpp"):
            with self.subTest(path=path):
                self.assert_refused(self.findings_for("int a = 1; // NOLINT\n", path), "line 1: a NOLINT must name")


if __name__ == "__main__":
    unittest.main()
