// Keeps the device of the tests between the cases of one file (GpuOfTests.hpp, P-0077), in the programs that
// compile this file, and checks it. The file has only one case, so whatever ran before that case is of
// another file, in any order of the cases.
#include <doctest/doctest.h>

#include "GpuOfTests.hpp"

namespace {

class DeviceOfEachFile final : public doctest::IReporter {
public:
    explicit DeviceOfEachFile(const doctest::ContextOptions& /*options*/) {
        gpu_of_tests::Kept().keeps = true;
    }

    void test_case_start(const doctest::TestCaseData& test) override {
        if (test.m_file != m_file) {
            Close();
            m_file = test.m_file;
        }
    }

    // A case that failed may leave the device in any state, and the next one must not fail because of it.
    void test_case_end(const doctest::CurrentTestCaseStats& result) override {
        if (result.failure_flags != 0) {
            Close();
        }
    }

    void test_run_end(const doctest::TestRunStats& /*result*/) override { Close(); }

    void report_query(const doctest::QueryData& /*query*/) override {}
    void test_run_start() override {}
    void test_case_reenter(const doctest::TestCaseData& /*test*/) override {}
    void test_case_exception(const doctest::TestCaseException& /*exception*/) override {}
    void subcase_start(const doctest::SubcaseSignature& /*subcase*/) override {}
    void subcase_end() override {}
    void log_assert(const doctest::AssertData& /*check*/) override {}
    void log_message(const doctest::MessageData& /*message*/) override {}
    void test_case_skipped(const doctest::TestCaseData& /*test*/) override {}

private:
    static void Close() { gpu_of_tests::Kept().gpu.reset(); }

    doctest::String m_file;
};

} // namespace

// A listener runs together with the usual output of doctest, and a reporter would take its place.
REGISTER_LISTENER("nexum_device_of_each_file", 1, DeviceOfEachFile);

TEST_CASE("the first case of a file finds no device of another file, and what it opens stays for the next") {
    CHECK(gpu_of_tests::Kept().gpu == nullptr);
    const auto gpu = gpu_of_tests::OpenGpu();
    CHECK(gpu_of_tests::OpenGpu() == gpu);
}
