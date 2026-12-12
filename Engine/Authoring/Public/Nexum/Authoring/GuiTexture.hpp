#pragma once

#include <cstdint>

#include "Nexum/Render/TextureStore.hpp"

namespace nexum::authoring {

// The identifier of a texture of the store for the image functions of ImGui (the ImTextureID of
// Nexum/Authoring/Gui.hpp), so a panel shows a texture of the store as ImGui shows its own, such as
// ImGui::Image(ImTextureRef(GuiTexture(texture)), size). The drawing of the shell turns the identifier back
// into the handle, and refuses the frame when the store refuses the handle (ToolShell::EndFrame). A handle of
// the store is never 0, the identifier ImGui keeps for no texture.
[[nodiscard]] std::uint64_t GuiTexture(render::TextureHandle texture) noexcept;

} // namespace nexum::authoring
