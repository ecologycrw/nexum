#include <cstddef>
#include <cstdio>
#include <span>
#include <string_view>
#include <vector>

#include "MuImport/App/Commands.hpp"
#include "Nexum/Platform/FailureReports.hpp"

namespace {

// The terminal: the output of the command on the standard output, and its errors on the standard error, after
// the output written before them.
class TerminalOutput final : public muimport::app::CommandOutput {
public:
    void WriteOutput(std::string_view text) override { std::fwrite(text.data(), 1, text.size(), stdout); }

    void WriteError(std::string_view text) override {
        std::fflush(stdout);
        std::fwrite(text.data(), 1, text.size(), stderr);
    }
};

} // namespace

// muimport check --data FOLDER, muimport import --data FOLDER --cache FOLDER and
// muimport export --cache FOLDER --model NAME [--textures FOLDER]... --out FILE (CA-11 to CA-13 of slice 3).
int main(int argc, char* argv[]) {
    nexum::platform::WriteFailuresAsTextWhenAsked();
    const std::span<char*> given(argv, static_cast<std::size_t>(argc));
    const std::vector<std::string_view> arguments(given.begin(), given.end());
    TerminalOutput terminal;
    return muimport::app::RunCommand(arguments, terminal);
}
