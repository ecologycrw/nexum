#pragma once

// The single public header of Dear ImGui (ADR 0049, item 3). The panels of each game call the functions of
// ImGui through it, as the rest of the code uses GLM through Nexum/Core/Math.hpp. The shell of the tools has
// an API of its own, without the types of ImGui (Nexum/Authoring/ToolShell.hpp). Like the whole module, this
// header exists only in the development build, so code of a game that used it outside the authoring mode
// would not even compile in the player build (INV-19). The internals of ImGui (imgui_internal.h) stay in the
// Private folder of Engine/Authoring.
#include <imgui.h>
