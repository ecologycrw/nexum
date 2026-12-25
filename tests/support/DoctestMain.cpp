// The main function of every test program (docs/adr/0025-ferramentas-de-verificacao.md).
#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>

#include <cstdlib>

#include "Nexum/TestSupport/FailuresAsText.hpp"

int main(int argc, char** argv) {
    nexum::test_support::ReportFailuresAsText();
    doctest::Context context(argc, argv);
    // The programs run through CTest, which gives them no argument, so the option --case of "scripts/dev.py
    // one" comes in this variable, already written as a filter of doctest. The script checks that at least
    // one case ran.
    if (const char* const filter = std::getenv("NEXUM_TEST_CASE")) {
        context.addFilter("test-case", filter);
    }
    return context.run();
}
