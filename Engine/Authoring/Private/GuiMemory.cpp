#include "GuiMemory.hpp"

#include <cstddef>
#include <cstring>
#include <limits>
#include <memory>

#include <imgui.h>

namespace nexum::authoring {

namespace {

// ImGui frees a block without giving its size, which std::allocator needs, so each block starts with a header
// that holds the size of the whole block. The header is as large as the alignment that new gives, so the part
// handed to ImGui keeps that alignment, as malloc would give it.
constexpr std::size_t kHeaderBytes = __STDCPP_DEFAULT_NEW_ALIGNMENT__;
static_assert(kHeaderBytes >= sizeof(std::size_t), "the header must hold the size of the block");

void* AllocateForGui(std::size_t size, void* /*userData*/) {
    // No block can be this large; like malloc, the request is refused with nothing instead of wrapping
    // around.
    if (size > std::numeric_limits<std::size_t>::max() - kHeaderBytes) {
        return nullptr;
    }
    const std::size_t blockBytes = kHeaderBytes + size;
    std::byte* const block = std::allocator<std::byte>{}.allocate(blockBytes);
    std::memcpy(block, &blockBytes, sizeof(blockBytes));
    return block + kHeaderBytes;
}

void FreeForGui(void* memory, void* /*userData*/) noexcept {
    // ImGui may free nothing, as free(nullptr) does.
    if (memory == nullptr) {
        return;
    }
    std::byte* const block = static_cast<std::byte*>(memory) - kHeaderBytes;
    std::size_t blockBytes = 0;
    std::memcpy(&blockBytes, block, sizeof(blockBytes));
    std::allocator<std::byte>{}.deallocate(block, blockBytes);
}

} // namespace

void AskGuiMemoryThroughGlobalNew() noexcept {
    ImGui::SetAllocatorFunctions(AllocateForGui, FreeForGui);
}

} // namespace nexum::authoring
