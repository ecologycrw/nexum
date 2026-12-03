// A fuzz function whose seed "fail" fails on purpose, as a real failure would: it writes what went wrong and
// aborts. CheckFailingSeed.cmake runs it with the main function of the seeds (FuzzSeedMain.cpp) and checks
// that the test ends at once, with the failure as text and no dialog (specs/0003-importador/spec.md, CA-02;
// P-0021). It is not declared with nexum_add_fuzz_target, so the fuzzing of the CI never runs it.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <span>

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    constexpr std::array<std::uint8_t, 4> failure{'f', 'a', 'i', 'l'};
    const std::span<const std::uint8_t> bytes(data, size);
    if (std::ranges::equal(bytes, failure)) {
        std::fputs("the seed fails on purpose\n", stderr);
        std::fflush(stderr);
        std::abort();
    }
    return 0;
}
