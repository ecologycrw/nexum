#include "Nexum/GridRpg/Camera/CameraZoom.hpp"

#include <algorithm>

#include "Nexum/Core/Assert.hpp"

namespace nexum::gridrpg {

namespace {

// The distance of the first level. Rules that are not complete may have none, so the assert comes before.
[[nodiscard]] double FirstDistance(const ZoomRules& rules) noexcept {
    NEXUM_ASSERT(rules.AreComplete());
    return rules.distances[rules.firstLevel];
}

} // namespace

CameraZoom::CameraZoom(const ZoomRules& rules) noexcept
    : m_rules(rules), m_level(rules.firstLevel), m_now(FirstDistance(rules)), m_before(m_now) {}

void CameraZoom::Step(std::int32_t levels) noexcept {
    const auto last = static_cast<std::int64_t>(m_rules.distances.size()) - 1;
    const std::int64_t asked = static_cast<std::int64_t>(m_level) + levels;
    m_level = static_cast<std::size_t>(std::clamp<std::int64_t>(asked, 0, last));
}

void CameraZoom::Advance() noexcept {
    m_before = m_now;
    m_now += (m_rules.distances[m_level] - m_now) * m_rules.partPerTick;
}

double CameraZoom::DistanceAt(float alpha) const noexcept {
    // Written so that an alpha that is not a number counts as 0.
    const double part = alpha > 0.0F ? std::min(alpha, 1.0F) : 0.0F;
    return m_before + ((m_now - m_before) * part);
}

} // namespace nexum::gridrpg
