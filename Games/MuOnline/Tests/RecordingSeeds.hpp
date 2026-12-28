#pragma once

// The seeds of the fuzz target muonline_recording (Tests/FuzzSeeds/Recording), by the name of their files:
// small recordings, for the tests that read them or replay them, with a window of MuClient or without one.

#include <filesystem>
#include <string>
#include <string_view>

namespace recording_seeds {

[[nodiscard]] inline std::string PathOf(std::string_view name) {
    const std::filesystem::path tests =
        std::filesystem::path(NEXUM_REFERENCE_RECORDING).parent_path().parent_path();
    return (tests / "FuzzSeeds" / "Recording" / name).string();
}

} // namespace recording_seeds
