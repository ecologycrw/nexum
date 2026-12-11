#include "Mu/Viewer/ViewerTitle.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace mu::viewer {

namespace {

// Keep the scaled values far below the largest 32-bit integer.
constexpr float kLargestHundredths = 1.0e7F;
constexpr std::uint32_t kHundredthsPerUnit = 100;
constexpr std::uint32_t kTenthsPerUnit = 10;

} // namespace

std::string_view ViewerTitle::Format(const ViewerStatus& status) noexcept {
    m_size = 0;
    Append("MuClient - ");
    Append(status.model);
    if (status.loading) {
        Append(" - loading");
        return {m_text.data(), m_size};
    }
    if (!status.drawable) {
        Append(" - no clip has keys: the model is not drawn");
        return {m_text.data(), m_size};
    }
    Append(" - clip ");
    AppendCount(status.clip + 1);
    Append(" of ");
    AppendCount(status.clipCount);
    if (status.keyCount == 0) {
        // The knowledge center: no real file has such a clip, and the original would close when drawing it
        // (its spec of the animations, section 7.1).
        Append(" (0 keys: the original would close when drawing it)");
    } else {
        Append(" (");
        AppendCount(status.keyCount);
        Append(status.keyCount == 1 ? " key)" : " keys)");
        Append(" - key ");
        AppendHundredths(status.frame);
    }
    Append(" - ");
    AppendHundredths(status.speed);
    Append(" keys per tick (not the game's) - ");
    Append(status.end == nexum::animation::ClipEnd::Repeat ? "Repeat" : "Stop at the end");
    if (status.paused) {
        Append(" - paused");
    }
    if (!status.lightOn) {
        Append(" - light off");
    }
    return {m_text.data(), m_size};
}

void ViewerTitle::Append(std::string_view text) noexcept {
    const std::size_t room = m_text.size() - m_size;
    const std::size_t count = std::min(text.size(), room);
    std::copy_n(text.begin(), count, m_text.begin() + static_cast<std::ptrdiff_t>(m_size));
    m_size += count;
}

void ViewerTitle::AppendCount(std::uint64_t value) noexcept {
    std::array<char, 20> digits{};
    const auto written = std::to_chars(digits.data(), digits.data() + digits.size(), value);
    Append(std::string_view(digits.data(), static_cast<std::size_t>(written.ptr - digits.data())));
}

void ViewerTitle::AppendHundredths(float value) noexcept {
    const float clean = std::isfinite(value) && value > 0.0F ? std::min(value, kLargestHundredths) : 0.0F;
    const auto hundredths = static_cast<std::uint32_t>(std::lround(clean * kHundredthsPerUnit));
    AppendCount(hundredths / kHundredthsPerUnit);
    Append(".");
    const std::uint32_t fraction = hundredths % kHundredthsPerUnit;
    AppendCount(fraction / kTenthsPerUnit);
    AppendCount(fraction % kTenthsPerUnit);
}

} // namespace mu::viewer
