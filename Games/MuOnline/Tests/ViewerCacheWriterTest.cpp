// Writes the cache of the tests of the model viewer of MuClient (CA-15 of slice 4 and CA-11 of slice 5),
// whose files are in ViewerTestCache.hpp, into the folder given, whose folders models/test, textures/test,
// textures/player, textures/monster and textures/skill exist.
//
// muonline_viewer_test_cache FOLDER

#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <span>
#include <string>

#include "Nexum/Platform/FileBytes.hpp"
#include "ViewerTestCache.hpp"

namespace {

constexpr int kWritten = 0;
constexpr int kFailed = 1;
constexpr int kUsage = 2;

void Report(const std::string& message) {
    const std::string line = message + "\n";
    std::fputs(line.c_str(), stderr);
}

} // namespace

int main(int argc, char* argv[]) {
    const std::span<char*> arguments(argv, static_cast<std::size_t>(argc));
    if (arguments.size() != 2) {
        std::fputs("Usage: muonline_viewer_test_cache FOLDER\n", stderr);
        return kUsage;
    }
    const std::filesystem::path folder(arguments[1]);
    auto files = viewer_test_cache::CacheFiles();
    if (!files) {
        Report("could not make the cache: " + files.error().message);
        return kFailed;
    }
    int result = kWritten;
    for (const viewer_test_cache::CacheFile& file : *files) {
        if (auto written = nexum::platform::WriteFileBytes(folder / file.name, file.bytes); !written) {
            Report(written.error().message);
            result = kFailed;
        }
    }
    return result;
}
