#pragma once

#include <chrono>

namespace nexum::time {

// Time of the wall clock in seconds, as a double (ADR 0038). The simulation counts whole
// ticks instead.
using Seconds = std::chrono::duration<double>;

} // namespace nexum::time
