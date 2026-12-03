// The main function of every test program (docs/adr/0025-ferramentas-de-verificacao.md).
#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>

#include "Nexum/TestSupport/FailuresAsText.hpp"

int main(int argc, char** argv) {
    nexum::test_support::ReportFailuresAsText();
    doctest::Context context(argc, argv);
    return context.run();
}
