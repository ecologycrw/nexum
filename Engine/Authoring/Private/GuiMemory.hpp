#pragma once

namespace nexum::authoring {

// Gives ImGui memory functions that ask through the global new of C++ (std::allocator), so the allocation
// counter of the tests sees every request of ImGui (CA-14 of slice 5). ImGui keeps them in globals of its
// own, for every context, so they must be given before the first context is created. Giving them again
// changes nothing: they keep no state.
void AskGuiMemoryThroughGlobalNew() noexcept;

} // namespace nexum::authoring
