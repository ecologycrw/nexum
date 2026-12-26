// Cases that do not reach their end: one that is stopped in the middle, as CTest does with a test that hangs,
// and one that crashes with no report. CheckUnfinishedCase.cmake runs them and checks that the output already
// has the name of the case (specs/0009-andar/spec.md, CA-03; P-0068). They are a program of their own, which
// never runs as a test by itself.
#include <doctest/doctest.h>

#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <thread>

namespace {

// On the error output, which the script reads apart. std::cerr would not do: it empties std::cout first, and
// the name of the case would come out because of this text.
void SayThatTheCaseStarted() {
    std::fputs("the case started\n", stderr);
    std::fflush(stderr);
}

} // namespace

TEST_CASE("a case that ends") {
    // Left in the memory of the program, as the text of most tests is.
    std::fputs("the text of the case that ended\n", stdout);
    CHECK(true);
}

TEST_CASE("[0009-CA-03] a case that waits to be stopped") {
    SayThatTheCaseStarted();
    // Longer than the longest wait of the script. It has an end so that the program never stays behind, even
    // when the script itself is stopped.
    std::this_thread::sleep_for(std::chrono::seconds(60));
    CHECK(true);
}

TEST_CASE("[0009-CA-03] a case that crashes without a report") {
    SayThatTheCaseStarted();
    // doctest reports an abort, with the name of the case. Without its handler, the program ends as in the
    // crashes that doctest does not see.
    std::signal(SIGABRT, SIG_DFL);
    std::abort();
}
