#include "Nexum/Render/TextureStore.hpp"

#include <string>
#include <utility>

#include <SDL3/SDL.h>

#include "GpuDeviceAccess.hpp"
#include "GpuResources.hpp"
#include "TextureStoreAccess.hpp"
#include "TextureUpload.hpp"

namespace nexum::render {

namespace {

[[nodiscard]] core::Result<void> CheckImage(const core::Image& image) {
    const std::uint32_t width = image.Width();
    const std::uint32_t height = image.Height();
    if (width == 0 || height == 0 || width > TextureStore::kMaxSide || height > TextureStore::kMaxSide) {
        return core::MakeError("a texture must be between 1 and " + std::to_string(TextureStore::kMaxSide) +
                               " pixels on each side, not " + std::to_string(width) + "x" +
                               std::to_string(height));
    }
    return {};
}

[[nodiscard]] core::Result<void> CheckSampling(TextureSampling sampling) {
    switch (sampling) {
    case TextureSampling::Smooth:
    case TextureSampling::Sharp:
        return {};
    }
    return core::MakeError("a texture must be smooth or sharp, not the unknown sampling " +
                           std::to_string(static_cast<unsigned>(sampling)));
}

} // namespace

core::Result<TextureStore> TextureStore::Create(GpuDevice& device, std::uint32_t capacity) {
    if (capacity == 0) {
        return core::MakeError("a texture store needs room for at least one texture");
    }
    return TextureStore(std::make_unique<State>(GpuDeviceAccess::Native(device), capacity));
}

TextureStore::TextureStore(std::unique_ptr<State> state) noexcept : m_state(std::move(state)) {}

TextureStore::TextureStore(TextureStore&& other) noexcept = default;

TextureStore& TextureStore::operator=(TextureStore&& other) noexcept = default;

TextureStore::~TextureStore() = default;

core::Result<TextureHandle> TextureStore::Upload(const core::Image& image, TextureSampling sampling) {
    if (auto valid = CheckImage(image); !valid) {
        return tl::unexpected(valid.error());
    }
    if (auto known = CheckSampling(sampling); !known) {
        return tl::unexpected(known.error());
    }
    if (Count() == Capacity()) {
        return core::MakeError("the texture store is full (" + std::to_string(Capacity()) + " textures)");
    }
    const TextureSize size{.width = image.Width(), .height = image.Height()};
    // At most 16384 x 16384 pixels of 4 bytes: 1 GiB, which fits in 32 bits.
    auto texture = UploadTexture(
        m_state->device,
        TextureContent{.type = SDL_GPU_TEXTURETYPE_2D, .size = size, .layers = 1, .pixels = image.Pixels()});
    if (!texture) {
        return tl::unexpected(texture.error());
    }
    return m_state->textures.Add(Texture{.gpu = std::move(*texture), .size = size, .sampling = sampling});
}

bool TextureStore::Release(TextureHandle texture) noexcept {
    return m_state->textures.Remove(texture);
}

std::optional<TextureSize> TextureStore::SizeOf(TextureHandle texture) const noexcept {
    const Texture* const found = m_state->textures.Find(texture);
    if (found == nullptr) {
        return std::nullopt;
    }
    return found->size;
}

std::uint32_t TextureStore::Count() const noexcept {
    return m_state->textures.Size();
}

std::uint32_t TextureStore::Capacity() const noexcept {
    return m_state->textures.Capacity();
}

} // namespace nexum::render
