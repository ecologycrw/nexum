#pragma once

#include <cstdint>
#include <memory>
#include <optional>

#include "Nexum/Core/Handle.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Render/GpuDevice.hpp"

namespace nexum::render {

// A texture of the GPU. Only this module sees what is inside; the rest of the engine holds a TextureHandle.
struct Texture;

// A reference to a texture of a TextureStore (III.6 of the reference spec): once the texture is released, the
// handle is refused, even when its place holds another texture.
using TextureHandle = core::Handle<Texture>;

struct TextureSize {
    std::uint32_t width = 0;
    std::uint32_t height = 0;

    friend bool operator==(const TextureSize&, const TextureSize&) = default;
};

// How an overlay draws a texture larger or smaller than it is (OverlayList). Each texture keeps its own, from
// its upload on. The scenes of 3D (SceneList) and the copies (DrawList) do not read it.
enum class TextureSampling : std::uint8_t {
    // Each pixel mixes the four nearest texels: no step between them, as pictures and letters ask for.
    Smooth,
    // Each pixel is the whole color of its nearest texel: the edges between the texels stay sharp at any
    // size, as an image with one texel for each cell of a grid asks for.
    Sharp,
};

// The textures of one GPU device, each in RGBA with 8 bits per channel, the order of core::Image. The store
// holds a fixed number of them and never grows. It must be destroyed before its device.
class TextureStore {
public:
    static constexpr std::uint32_t kMaxSide = kMaxTextureSide;

    [[nodiscard]] static core::Result<TextureStore> Create(GpuDevice& device, std::uint32_t capacity);

    TextureStore(TextureStore&& other) noexcept;
    TextureStore& operator=(TextureStore&& other) noexcept;
    TextureStore(const TextureStore&) = delete;
    TextureStore& operator=(const TextureStore&) = delete;
    ~TextureStore();

    // Sends an image to the GPU as a new texture, smooth unless the caller says otherwise. The GPU has the
    // pixels before it runs any later frame. An empty image, a side above kMaxSide, a sampling the engine
    // does not know and a full store are refused.
    [[nodiscard]] core::Result<TextureHandle> Upload(const core::Image& image,
                                                     TextureSampling sampling = TextureSampling::Smooth);

    // Releases the texture. Returns false, and changes nothing, when the handle is refused. A frame already
    // sent to the GPU still draws the texture: the GPU frees it afterwards.
    bool Release(TextureHandle texture) noexcept;

    // The size of the texture, or nothing when the handle is refused.
    [[nodiscard]] std::optional<TextureSize> SizeOf(TextureHandle texture) const noexcept;

    [[nodiscard]] std::uint32_t Count() const noexcept;
    [[nodiscard]] std::uint32_t Capacity() const noexcept;

private:
    struct State;
    friend struct TextureStoreAccess;
    template <typename Store>
    friend struct StoreDevice;

    explicit TextureStore(std::unique_ptr<State> state) noexcept;

    std::unique_ptr<State> m_state;
};

} // namespace nexum::render
