#include "DrawBridge.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <type_traits>

#include "Nexum/Authoring/GuiTexture.hpp"
#include "Nexum/Core/Assert.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Rgba8.hpp"

namespace nexum::authoring {

// The vertex of ImGui has the layout of the vertex of the overlay (ADR 0049), so the bridge copies it as it
// is. The color of ImGui, an ImU32 made by IM_COL32, keeps red in its lowest byte, and the three systems keep
// the lowest byte first in memory (INV-15): its bytes are red, green, blue and alpha, the order of
// core::Rgba8.
static_assert(sizeof(ImDrawVert) == sizeof(render::OverlayVertex));
static_assert(offsetof(ImDrawVert, pos) == offsetof(render::OverlayVertex, position));
static_assert(offsetof(ImDrawVert, uv) == offsetof(render::OverlayVertex, uv));
static_assert(offsetof(ImDrawVert, col) == offsetof(render::OverlayVertex, color));
static_assert(std::is_trivially_copyable_v<ImDrawVert> &&
              std::is_trivially_copyable_v<render::OverlayVertex>);
static_assert(IM_COL32_R_SHIFT == 0 && IM_COL32_G_SHIFT == 8 && IM_COL32_B_SHIFT == 16 &&
              IM_COL32_A_SHIFT == 24);
static_assert(std::endian::native == std::endian::little);
// The indices of ImGui have the 16 bits of those of the overlay.
static_assert(std::is_same_v<ImDrawIdx, render::OverlayIndex>);
// The identifier of a texture of ImGui holds the 64 bits of a handle of the store.
static_assert(sizeof(ImTextureID) == sizeof(std::uint64_t));

namespace {

// The generation of a handle is in the high half of the identifier of ImGui, and its slot in the low one. The
// generations of the store start at 1, so the identifier of a handle is never ImTextureID_Invalid, 0.
constexpr unsigned kGenerationShift = 32;
constexpr std::uint64_t kSlotBits = 0xFFFF'FFFFU;

// How many vertices the bridge converts at a time, on the stack, before it adds them to the overlay.
constexpr std::size_t kVertexBatch = 256;

constexpr std::size_t kRgbaBytes = 4;
constexpr std::uint8_t kOpaque = 255;

[[nodiscard]] render::TextureHandle HandleOf(ImTextureID texture) noexcept {
    return render::TextureHandle{.index = static_cast<std::uint32_t>(texture & kSlotBits),
                                 .generation = static_cast<std::uint32_t>(texture >> kGenerationShift)};
}

// The pixels of a texture of ImGui as an image of the engine: those of four channels as they are, and those
// of one channel, the alpha, as white with that alpha.
[[nodiscard]] core::Result<core::Image> ImageOf(const ImTextureData& texture) {
    constexpr auto kMaxSide = static_cast<int>(render::TextureStore::kMaxSide);
    if (texture.Pixels == nullptr || texture.Width <= 0 || texture.Height <= 0 || texture.Width > kMaxSide ||
        texture.Height > kMaxSide) {
        return core::MakeError("ImGui asks for a texture of " + std::to_string(texture.Width) + "x" +
                               std::to_string(texture.Height) + " pixels, which the store cannot hold");
    }
    const bool rgba = texture.Format == ImTextureFormat_RGBA32;
    NEXUM_ASSERT(texture.BytesPerPixel == (rgba ? static_cast<int>(kRgbaBytes) : 1));
    core::Image image(static_cast<std::uint32_t>(texture.Width), static_cast<std::uint32_t>(texture.Height));
    const std::span<core::Rgba8> pixels = image.Pixels();
    const std::span<const unsigned char> bytes(texture.Pixels,
                                               static_cast<std::size_t>(texture.GetSizeInBytes()));
    for (std::size_t place = 0; place < pixels.size(); ++place) {
        if (rgba) {
            const std::span<const unsigned char> pixel = bytes.subspan(place * kRgbaBytes, kRgbaBytes);
            pixels[place] = core::Rgba8{.r = pixel[0], .g = pixel[1], .b = pixel[2], .a = pixel[3]};
        } else {
            pixels[place] = core::Rgba8{.r = kOpaque, .g = kOpaque, .b = kOpaque, .a = bytes[place]};
        }
    }
    return image;
}

// Releases the texture of the store that a texture of ImGui has, if it has one, and tells ImGui that it has
// none. ImGui asks for it again at the next frame, unless it was going to destroy it.
void Forget(ImTextureData& texture, render::TextureStore& store) noexcept {
    if (texture.TexID != ImTextureID_Invalid) {
        store.Release(HandleOf(texture.TexID));
    }
    texture.SetTexID(ImTextureID_Invalid);
    texture.SetStatus(ImTextureStatus_Destroyed);
}

// Sends the pixels of a texture of ImGui to the store, whole, as a new texture, and releases the one it had.
[[nodiscard]] core::Result<void> SendWhole(ImTextureData& texture, render::TextureStore& store) {
    auto image = ImageOf(texture);
    if (!image) {
        return tl::unexpected(image.error());
    }
    Forget(texture, store);
    auto sent = store.Upload(*image);
    if (!sent) {
        return core::MakeError("the store refused a texture of ImGui: " + sent.error().message);
    }
    texture.SetTexID(GuiTexture(*sent));
    texture.SetStatus(ImTextureStatus_OK);
    return {};
}

// The pixels whose centers are inside both a clip rectangle of ImGui (its left, top, right and bottom edges,
// in pixels of the target) and the target, or nothing when no pixel is. A pixel is inside when its center
// is, as the GPU fills a triangle.
[[nodiscard]] std::optional<render::ClipRect> CutToTarget(const ImVec4& clip, const ImVec2& target) noexcept {
    // No target is larger than a texture, and the bound keeps every edge in 32 bits.
    constexpr auto kMaxSide = static_cast<float>(render::TextureStore::kMaxSide);
    const float left = std::max(clip.x, 0.0F);
    const float top = std::max(clip.y, 0.0F);
    const float right = std::min({clip.z, target.x, kMaxSide});
    const float bottom = std::min({clip.w, target.y, kMaxSide});
    // Also true when an edge is not a number.
    if (!(left < right && top < bottom)) {
        return std::nullopt;
    }
    // The first pixel whose center is at or after an edge.
    const auto pixelAfter = [](float edge) { return static_cast<std::int32_t>(std::ceil(edge - 0.5F)); };
    const std::int32_t x = pixelAfter(left);
    const std::int32_t y = pixelAfter(top);
    const std::int32_t width = pixelAfter(right) - x;
    const std::int32_t height = pixelAfter(bottom) - y;
    if (width <= 0 || height <= 0) {
        return std::nullopt;
    }
    return render::ClipRect{.x = x, .y = y, .width = width, .height = height};
}

// Where the overlay holds the vertices and the indices of a list of ImGui.
struct ListPlace {
    std::uint32_t firstVertex = 0;
    std::uint32_t firstIndex = 0;
};

// Adds the vertices of a list of ImGui after those of the overlay, as they are.
[[nodiscard]] core::Result<void> CopyVertices(const ImVector<ImDrawVert>& vertices,
                                              render::OverlayList& overlay) {
    const std::span<const ImDrawVert> source(vertices.Data, static_cast<std::size_t>(vertices.Size));
    std::array<render::OverlayVertex, kVertexBatch> batch;
    for (std::size_t start = 0; start < source.size(); start += kVertexBatch) {
        const std::span<const ImDrawVert> part =
            source.subspan(start, std::min(kVertexBatch, source.size() - start));
        std::ranges::transform(part, batch.begin(), [](const ImDrawVert& vertex) {
            return std::bit_cast<render::OverlayVertex>(vertex);
        });
        if (auto added = overlay.AddVertices(std::span(batch).first(part.size())); !added) {
            return tl::unexpected(added.error());
        }
    }
    return {};
}

// Adds a command of ImGui to the overlay, with the indices and the vertices of its list where `place` says.
[[nodiscard]] core::Result<void> AddGuiCommand(const ImDrawCmd& command, const ListPlace& place,
                                               const ImVec2& target, const render::TextureStore& store,
                                               render::OverlayList& overlay) {
    if (command.UserCallback != nullptr) {
        return core::MakeError("ImGui draws a callback, which the overlay cannot hold");
    }
    if (command.ElemCount == 0) {
        return {};
    }
    const std::optional<render::ClipRect> clip = CutToTarget(command.ClipRect, target);
    if (!clip) {
        return {};
    }
    const render::TextureHandle texture = HandleOf(command.TexRef.GetTexID());
    if (!store.SizeOf(texture).has_value()) {
        return core::MakeError("ImGui draws a texture that is not in the store");
    }
    return overlay.AddCommand(render::OverlayCommand{.texture = texture,
                                                     .clip = *clip,
                                                     .firstIndex = place.firstIndex + command.IdxOffset,
                                                     .indexCount = command.ElemCount,
                                                     .vertexOffset = place.firstVertex + command.VtxOffset});
}

// Adds a list of ImGui to the overlay: its vertices, its indices and its commands.
[[nodiscard]] core::Result<void> AddDrawList(const ImDrawList& list, const ImVec2& target,
                                             const render::TextureStore& store,
                                             render::OverlayList& overlay) {
    const auto firstVertex = static_cast<std::uint32_t>(overlay.Vertices().size());
    if (auto copied = CopyVertices(list.VtxBuffer, overlay); !copied) {
        return copied;
    }
    const auto firstIndex = overlay.AddIndices(std::span<const render::OverlayIndex>(
        list.IdxBuffer.Data, static_cast<std::size_t>(list.IdxBuffer.Size)));
    if (!firstIndex) {
        return tl::unexpected(firstIndex.error());
    }
    const ListPlace place{.firstVertex = firstVertex, .firstIndex = *firstIndex};
    for (const ImDrawCmd& command : list.CmdBuffer) {
        if (auto added = AddGuiCommand(command, place, target, store, overlay); !added) {
            return added;
        }
    }
    return {};
}

} // namespace

std::uint64_t GuiTexture(render::TextureHandle texture) noexcept {
    return (std::uint64_t{texture.generation} << kGenerationShift) | texture.index;
}

core::Result<void> UpdateGuiTextures(ImVector<ImTextureData*>& textures, render::TextureStore& store) {
    for (ImTextureData* const texture : textures) {
        NEXUM_ASSERT(texture != nullptr);
        switch (texture->Status) {
        case ImTextureStatus_WantCreate:
        case ImTextureStatus_WantUpdates:
            if (auto sent = SendWhole(*texture, store); !sent) {
                return sent;
            }
            break;
        case ImTextureStatus_WantDestroy:
            Forget(*texture, store);
            break;
        case ImTextureStatus_OK:
        case ImTextureStatus_Destroyed:
            break;
        }
    }
    return {};
}

void ReleaseGuiTextures(ImVector<ImTextureData*>& textures, render::TextureStore& store) noexcept {
    for (ImTextureData* const texture : textures) {
        NEXUM_ASSERT(texture != nullptr);
        if (texture->TexID != ImTextureID_Invalid) {
            Forget(*texture, store);
        }
    }
}

core::Result<void> FillOverlay(const ImDrawData& drawData, const render::TextureStore& store,
                               render::OverlayList& overlay) {
    // The shell gives ImGui the target in pixels, from its top-left corner, with a scale of 1
    // (ToolShell::BeginFrame), so the positions and the clip rectangles of ImGui are pixels of the target.
    NEXUM_ASSERT(drawData.DisplayPos.x == 0.0F && drawData.DisplayPos.y == 0.0F);
    NEXUM_ASSERT(drawData.FramebufferScale.x == 1.0F && drawData.FramebufferScale.y == 1.0F);
    for (const ImDrawList* const list : drawData.CmdLists) {
        NEXUM_ASSERT(list != nullptr);
        if (auto added = AddDrawList(*list, drawData.DisplaySize, store, overlay); !added) {
            return added;
        }
    }
    return {};
}

} // namespace nexum::authoring
