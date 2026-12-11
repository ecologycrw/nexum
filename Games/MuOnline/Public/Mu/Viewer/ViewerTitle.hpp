#pragma once

// The title of the window of the model viewer, only in the development build (the plan of slice 4, "O
// visualizador"): the model, the clip, the key and the speed, as one line such as
// "MuClient - monster/monster01 - clip 3 of 7 (12 keys) - key 4.25 - 0.25 keys per tick (not the game's) -
// Repeat". The viewer has no other screen for what it shows until the authoring interface arrives (TD-0052).

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "Nexum/Animation/FrameAdvance.hpp"

namespace mu::viewer {

// What the title shows.
struct ViewerStatus {
    // The name of the model in the cache, as --model gives it.
    std::string_view model;
    // The worker still reads the model, or the main thread still sends it to the GPU.
    bool loading = true;
    // Some clip of the model has keys. Without any, the model is not drawn.
    bool drawable = false;
    // The clip that plays, from 0, of `clipCount`, and its keys.
    std::size_t clip = 0;
    std::size_t clipCount = 0;
    std::uint16_t keyCount = 0;
    // The frame of the clip, a key with a fraction, and the speed, in keys per tick.
    float frame = 0.0F;
    float speed = 0.0F;
    nexum::animation::ClipEnd end = nexum::animation::ClipEnd::Repeat;
    bool paused = false;
    bool lightOn = true;
};

class ViewerTitle {
public:
    // The title of `status`, built in place without asking for memory (INV-13); a model name too long for the
    // title is cut. It stays valid until the next call.
    [[nodiscard]] std::string_view Format(const ViewerStatus& status) noexcept;

private:
    void Append(std::string_view text) noexcept;
    void AppendCount(std::uint64_t value) noexcept;
    // `value` with two digits after the point, rounded; a negative or not-a-number value counts as zero.
    void AppendHundredths(float value) noexcept;

    // Enough for the longest title with a model name of 255 bytes, the longest the cache has.
    std::array<char, 512> m_text{};
    std::size_t m_size = 0;
};

} // namespace mu::viewer
