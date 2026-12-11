#pragma once

#include <optional>

#include <SDL3/SDL.h>

#include "Nexum/Core/Result.hpp"
#include "Nexum/Platform/Application.hpp"

namespace nexum::platform {

// The neutral event of a key, a button of the mouse, a move of the pointer or a turn of the wheel of SDL.
// Empty for the other events of SDL, and for a key or a button outside the lists of Nexum/Platform/Input.hpp.
[[nodiscard]] std::optional<Event> TranslateInput(const SDL_Event& event) noexcept;

// The event of SDL that TranslateInput turns back into `event`, or why there is none (SendSyntheticInput).
[[nodiscard]] core::Result<SDL_Event> ToSdlInput(const Event& event);

} // namespace nexum::platform
