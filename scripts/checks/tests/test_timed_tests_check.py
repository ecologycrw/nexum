import unittest

from support import TempRepositoryTest

from nexum_checks import cli, timed_tests_check

TEST = "Engine/Net/Tests/LinkTest.cpp"
CMAKE = "Engine/Net/Tests/CMakeLists.txt"
PROGRAM = "nexum_add_tests(nexum_net_tests\n    SOURCES LinkTest.cpp\n    DEPS Nexum::Net)\n"
ALONE = "set_tests_properties(nexum_net_tests PROPERTIES RUN_SERIAL TRUE)\n"
HEAD = 'TEST_CASE("a") {\n    const MonotonicClock clock;\n'
LIMIT = HEAD + "    CHECK(clock.Elapsed() < Seconds{0.5});\n}\n"

# Each one fails when a real time passes a limit.
REFUSED = {
    "straight": LIMIT,
    "a number": HEAD + "    CHECK(clock.Elapsed().count() <= 0.5);\n}\n",
    "the other way round": HEAD + "    REQUIRE(Seconds{0.5} > clock.Elapsed());\n}\n",
    "denied": HEAD + "    CHECK_FALSE(clock.Elapsed() >= kLimit);\n}\n",
    "with a message": HEAD + '    CHECK_MESSAGE(clock.Elapsed() < kLimit, "slow");\n}\n',
    "by name": HEAD + "    CHECK_LT(clock.Elapsed(), kLimit);\n}\n",
    "through a variable": HEAD + "    const Seconds spent = clock.Elapsed();\n    CHECK(spent < kLimit);\n}\n",
    "with another condition": HEAD + "    const auto spent = clock.Elapsed();\n    CHECK(ok && spent < kLimit);\n}\n",
    "the longest of a loop": HEAD + "    Seconds longest{0.0};\n    for (int i = 0; i < 3; ++i) {\n"
                             "        longest = std::max(longest, clock.Elapsed());\n    }\n"
                             "    CHECK(longest < kLimit);\n}\n",
    "in a subcase": HEAD + '    SUBCASE("b") {\n        CHECK(clock.Elapsed() < kLimit);\n    }\n}\n',
    "a lap": 'TEST_CASE("a") {\n    nexum::time::MonotonicClock clock;\n    CHECK(clock.Lap() < kLimit);\n}\n',
    "in a lambda": HEAD + "    Run([&] { CHECK(clock.Elapsed() < kLimit); });\n}\n",
}
# None fails because the computer is busy: refusing one of them would be a false alarm.
ACCEPTED = {
    "a least time": HEAD + "    CHECK(clock.Elapsed() >= Seconds{0.5});\n}\n",
    "the patience of a loop": HEAD + "    while (!done && clock.Elapsed() < kPatience) {\n        Step();\n    }\n"
                              "    CHECK(done);\n}\n",
    "two real times": HEAD + "    const Seconds first = clock.Elapsed();\n    CHECK(first <= clock.Elapsed());\n}\n",
    "a clock with times of the test": 'TEST_CASE("a") {\n    TickClock clock;\n    CHECK(clock.Elapsed() < kLimit);\n}\n',
    "the same name in another test": HEAD + '}\n\nTEST_CASE("b") {\n    TickClock clock;\n'
                                     "    CHECK(clock.Elapsed() < kLimit);\n}\n",
    "the same name in an inner block": HEAD + "    {\n        TickClock clock;\n"
                                       "        CHECK(clock.Elapsed() < kLimit);\n    }\n}\n",
    "a comment and a text": HEAD + '    // CHECK(clock.Elapsed() < kLimit);\n    Log("CHECK(clock.Elapsed() < 1)");\n}\n',
    "another value": HEAD + "    const Seconds spent = clock.Elapsed();\n    CHECK(count < 3);\n    Use(spent);\n}\n",
    "a time only shown": HEAD + '    MESSAGE("took ", clock.Elapsed().count());\n}\n',
    "a field with the name": HEAD + "    const Seconds longest = clock.Elapsed();\n    CHECK(run.longest <= 40ms);\n}\n",
}


class TimedTestsTests(TempRepositoryTest):
    """A test with a limit of real time runs alone, and nothing else has to (P-0061)."""

    def check(self, code: str = LIMIT, cmake: str = PROGRAM) -> str:
        self.write(TEST, code)
        self.write(CMAKE, cmake)
        return self.messages(timed_tests_check.run(self.root))

    def test_a_limit_of_real_time_is_refused_in_every_form(self) -> None:
        for name, code in REFUSED.items():
            with self.subTest(form=name):
                self.assertEqual(len(timed_tests_check.time_limits(code)), 1)
                self.assertIn("[timed-tests]", self.check(code))

    def test_a_test_that_no_busy_computer_fails_is_accepted(self) -> None:
        for name, code in ACCEPTED.items():
            with self.subTest(form=name):
                self.assertEqual(self.check(code), "")

    def test_the_refusal_says_the_line_the_program_and_what_to_do(self) -> None:
        self.assertEqual(self.check(), f"[timed-tests] {TEST}: line 3: this test fails when a real time passes a "
                         "limit, and nexum_net_tests runs together with other programs: give it RUN_SERIAL TRUE with "
                         f"set_tests_properties( in {CMAKE} (P-0061)")

    def test_a_program_that_runs_alone_is_accepted(self) -> None:
        self.assertEqual(self.check(cmake=PROGRAM + ALONE), "")
        self.assertEqual(self.check(cmake=PROGRAM + "set_tests_properties(nexum_net_tests PROPERTIES\n"
                                    '    ENVIRONMENT "A=1"\n    RUN_SERIAL TRUE)\n'), "")

    def test_the_mark_turned_off_or_of_another_program_does_not_count(self) -> None:
        for mark in (ALONE.replace("TRUE", "FALSE"), ALONE.replace("nexum_net_tests", "nexum_core_tests"), f"# {ALONE}"):
            with self.subTest(mark=mark):
                self.assertIn("nexum_net_tests runs together", self.check(cmake=PROGRAM + mark))

    def test_a_source_added_later_belongs_to_the_program(self) -> None:
        added = "nexum_add_tests(nexum_net_tests\n    SOURCES A.cpp)\ntarget_sources(nexum_net_tests PRIVATE LinkTest.cpp)\n"
        self.assertIn("nexum_net_tests runs together", self.check(cmake=added))
        self.assertEqual(self.check(cmake=added + ALONE), "")

    def test_the_second_run_with_direct3d12_also_runs_alone(self) -> None:
        second = PROGRAM + "nexum_add_direct3d12_run(nexum_net_tests)\n" + ALONE
        self.assertIn("nexum_net_tests_direct3d12 runs together", self.check(cmake=second))
        self.assertEqual(self.check(cmake=second + ALONE.replace("nexum_net_tests", "nexum_net_tests_direct3d12")), "")

    def test_the_check_runs_with_the_others(self) -> None:
        self.assertIs(cli.CHECKS["timed-tests"], timed_tests_check.run)


if __name__ == "__main__":
    unittest.main()
