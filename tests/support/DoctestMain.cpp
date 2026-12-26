// The main function of every test program (docs/adr/0025-ferramentas-de-verificacao.md).
#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdlib>
#include <ostream>
#include <string_view>

#include "Nexum/TestSupport/FailuresAsText.hpp"

namespace {

// The name of the file is enough to find the case, and the folder would only make each line longer.
[[nodiscard]] std::string_view WithoutFolder(std::string_view path) {
    const std::size_t separator = path.find_last_of("/\\");
    return separator == std::string_view::npos ? path : path.substr(separator + 1);
}

// Writes the name and the file of each case before it starts, so the output of a program that hangs or
// crashes says in which case it was (P-0068). The output is emptied each time: with CTest, a program keeps
// the text in its memory and delivers it in blocks, and what is still there when the program is stopped is
// lost.
class CaseNames final : public doctest::IReporter {
public:
    explicit CaseNames(const doctest::ContextOptions& options) : m_output(*options.cout) {}

    void test_case_start(const doctest::TestCaseData& test) override {
        m_output << "running the case " << test.m_name << " (" << WithoutFolder(test.m_file.c_str()) << ")\n"
                 << std::flush;
    }

    void report_query(const doctest::QueryData&) override {}
    void test_run_start() override {}
    void test_run_end(const doctest::TestRunStats&) override {}
    void test_case_reenter(const doctest::TestCaseData&) override {}
    void test_case_end(const doctest::CurrentTestCaseStats&) override {}
    void test_case_exception(const doctest::TestCaseException&) override {}
    void subcase_start(const doctest::SubcaseSignature&) override {}
    void subcase_end() override {}
    void log_assert(const doctest::AssertData&) override {}
    void log_message(const doctest::MessageData&) override {}
    void test_case_skipped(const doctest::TestCaseData&) override {}

private:
    std::ostream& m_output;
};

} // namespace

// A listener runs together with the usual output of doctest, and a reporter would take its place.
REGISTER_LISTENER("nexum_case_names", 1, CaseNames);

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
