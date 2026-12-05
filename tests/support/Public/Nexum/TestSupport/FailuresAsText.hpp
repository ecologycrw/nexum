#pragma once

#include <cstdlib>

#if defined(_MSC_VER) && defined(_DEBUG)
#include <crtdbg.h>

#include <initializer_list>
#endif

namespace nexum::test_support {

// On Windows, a failed assertion or an abort opens a dialog that stops the test program until someone clicks
// it. The failure is written as text instead, so it shows in the output of the verification and of the CI.
// Every main function of tests/support calls it first: the one of the doctest programs and the one that runs
// the seeds of a fuzz target (P-0021).
inline void ReportFailuresAsText() noexcept {
#if defined(_MSC_VER)
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#if defined(_DEBUG)
    for (const int kind : {_CRT_WARN, _CRT_ERROR, _CRT_ASSERT}) {
        _CrtSetReportMode(kind, _CRTDBG_MODE_FILE);
        _CrtSetReportFile(kind, _CRTDBG_FILE_STDERR);
    }
#endif
#endif
}

} // namespace nexum::test_support
