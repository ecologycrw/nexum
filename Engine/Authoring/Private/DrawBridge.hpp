#pragma once

#include <imgui.h>

#include "Nexum/Core/Result.hpp"
#include "Nexum/Render/OverlayList.hpp"
#include "Nexum/Render/TextureStore.hpp"

namespace nexum::authoring {

// The draw bridge of the shell (CA-14 and CA-15 of slice 5): the textures ImGui asks for go to the texture
// store of the screen, and what ImGui draws becomes the overlay of the Render module. It uses only what the
// Render module gives every module, so the library of the GPU never appears here (INV-10).
//
// The textures follow the protocol of ImGui 1.93 (ImTextureData and its ImTextureStatus): ImGui keeps the
// pixels of each texture, such as the atlas of its letters, and asks the bridge to create a texture, to
// update it when it gains letters, and to destroy it. When the atlas no longer has room, ImGui makes a new
// texture, larger, and asks to destroy the old one at the next frame. The identifier of each texture of ImGui
// (ImTextureID) holds the handle of the store (GuiTexture).

// Does what ImGui asks of each of its textures, in the store: a texture to create, or one that gained
// letters, is sent whole as a new texture of the store, whose handle it keeps, and its old one is released; a
// texture to destroy is released. A frame already sent to the GPU still draws a released texture, and no
// command of this frame names it any more. Only the textures that gained letters or are new are sent, so a
// frame like the one before sends nothing. Returns an error when the store refuses a texture, which ImGui
// then asks for again at the next frame.
[[nodiscard]] core::Result<void> UpdateGuiTextures(ImVector<ImTextureData*>& textures,
                                                   render::TextureStore& store);

// Releases each texture of ImGui that is in the store. ImGui asks for each of them again at the next frame.
void ReleaseGuiTextures(ImVector<ImTextureData*>& textures, render::TextureStore& store) noexcept;

// Adds to the overlay, after what it holds, what ImGui draws in a frame: the vertices and the indices of each
// list of ImGui copied as they are, and each command, in its order, with the handle of its texture and its
// clip rectangle cut to the target. A command with nothing left inside the target is left out. Returns an
// error, with the reason, when a command draws a texture that is not in the store, when a command is a
// callback, which the overlay cannot hold, and when the overlay is full; the overlay may then hold part of
// the frame.
[[nodiscard]] core::Result<void> FillOverlay(const ImDrawData& drawData, const render::TextureStore& store,
                                             render::OverlayList& overlay);

} // namespace nexum::authoring
