#pragma once

// The real cache of MU, for the tests that compare it with the knowledge center. They run only on the
// computer of the developer, with the cache that muimport made from the files of the game, whose folder
// NEXUM_REAL_CACHE names. Without the variable, as in the CI, each test writes that it is skipped, and CTest
// reports the program as skipped, never as passed (SKIP_REGULAR_EXPRESSION in CMakeLists.txt). Only the cache
// is read (INV-08): nothing of the files of the game, nor the path of the cache, is in the repository
// (INV-17).

#include <doctest/doctest.h>

#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>

#include "Nexum/AssetLoading/FolderSource.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Platform/EnvironmentPath.hpp"

namespace real_cache {

// The variable that names the folder of the real cache.
inline constexpr const char* kRealCacheVariable = "NEXUM_REAL_CACHE";

// The cache that NEXUM_REAL_CACHE names, mounted in a VFS as the viewer mounts it.
struct RealCache {
    // The variable names a folder.
    bool named = false;
    // Why the folder could not be mounted as a cache; empty when it was.
    std::string failure;
    nexum::assets::Vfs vfs;
};

[[nodiscard]] inline RealCache OpenRealCache() {
    RealCache cache;
    const std::optional<std::filesystem::path> folder = nexum::platform::EnvironmentPath(kRealCacheVariable);
    if (!folder) {
        return cache;
    }
    cache.named = true;
    auto source = nexum::asset_loading::FolderSource::Open(*folder);
    if (!source) {
        cache.failure = std::string("could not open the folder that ") + kRealCacheVariable +
                        " names: " + source.error().message;
        return cache;
    }
    if (auto mounted = cache.vfs.Mount(std::move(*source), 0); !mounted) {
        cache.failure = std::string("could not mount the folder that ") + kRealCacheVariable +
                        " names: " + mounted.error().message;
        return cache;
    }
    // Only a cache that muimport made has its index.
    if (auto found = cache.vfs.Find(nexum::assets::kCacheIndexName); !found) {
        cache.failure = std::string("the folder that ") + kRealCacheVariable +
                        " names is not a cache made by muimport: " + found.error().message;
    }
    return cache;
}

// The VFS of the real cache, opened once for all the tests; or nothing, after writing that the test is
// skipped, when NEXUM_REAL_CACHE names no folder. A folder that is not a cache fails the test.
[[nodiscard]] inline const nexum::assets::Vfs* RealCacheOrSkip() {
    static const RealCache cache = OpenRealCache();
    if (!cache.named) {
        std::fputs("skipped: NEXUM_REAL_CACHE does not name the folder of a cache made by muimport\n",
                   stdout);
        return nullptr;
    }
    REQUIRE_MESSAGE(cache.failure.empty(), cache.failure);
    return &cache.vfs;
}

} // namespace real_cache
