#pragma once

// A path that an environment variable names. The system gives the program its environment variables when it
// starts; the developer uses one to name a folder of his own computer, such as the cache that a test reads
// only there.

#include <filesystem>
#include <optional>

namespace nexum::platform {

// The path that the environment variable `name` names, from its value in UTF-8 on every system, or none when
// the program does not have the variable or its value is empty: an empty path would name the current folder.
// Nothing checks that the path exists. Runs on any thread.
[[nodiscard]] std::optional<std::filesystem::path> EnvironmentPath(const char* name);

} // namespace nexum::platform
