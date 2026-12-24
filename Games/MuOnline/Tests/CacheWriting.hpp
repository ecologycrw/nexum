#pragma once

// The programs that write a cache of the tests into a folder, for the tests of MuClient
// (App/CMakeLists.txt): muonline_viewer_test_cache (ViewerCacheWriterTest.cpp) and muonline_map_test_cache
// (MapCacheWriterTest.cpp). Each gives its files, and this writes them.

#include <cstdio>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

#include "Nexum/Core/Result.hpp"
#include "Nexum/Platform/FileBytes.hpp"
#include "ViewerTestCache.hpp"

namespace cache_writing {

inline constexpr int kWritten = 0;
inline constexpr int kFailed = 1;
inline constexpr int kUsage = 2;

inline void Report(const std::string& message) {
    const std::string line = message + "\n";
    std::fputs(line.c_str(), stderr);
}

// Writes the files into the folder that the command line gives, whose own folders exist, and returns the exit
// code of the program.
[[nodiscard]] inline int
WriteCache(std::span<char*> arguments, const std::string& program,
           const nexum::core::Result<std::vector<viewer_test_cache::CacheFile>>& files) {
    if (arguments.size() != 2) {
        Report("Usage: " + program + " FOLDER");
        return kUsage;
    }
    if (!files) {
        Report("could not make the cache: " + files.error().message);
        return kFailed;
    }
    const std::filesystem::path folder(arguments[1]);
    int result = kWritten;
    for (const viewer_test_cache::CacheFile& file : *files) {
        if (auto written = nexum::platform::WriteFileBytes(folder / file.name, file.bytes); !written) {
            Report(written.error().message);
            result = kFailed;
        }
    }
    return result;
}

} // namespace cache_writing
