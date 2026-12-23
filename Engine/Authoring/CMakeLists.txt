# The shell of the authoring tools and the owner of Dear ImGui (docs/adr/0049-imgui-no-engine-authoring.md). The
# module exists only in the development build: the top-level CMakeLists.txt adds it only inside the
# if(NEXUM_AUTHORING) block (INV-19). ImGui appears only here, in the Private folder and in the single header
# Nexum/Authoring/Gui.hpp (INV-10).
find_package(imgui CONFIG REQUIRED)

# The single header Nexum/Authoring/Gui.hpp includes imgui.h, so ImGui is a public dependency of the module: the
# panels of each game use ImGui through that header, never by linking the library themselves (ADR 0049, item 3). The
# shell takes the events of the platform and the time of each frame in its API, and fills the overlay of the Render
# module with what ImGui draws, with the textures of ImGui in a texture store.
nexum_add_library(nexum_authoring
    ALIAS Nexum::Authoring
    SOURCES
        Private/ArrangementCheck.cpp
        Private/DockingText.cpp
        Private/DrawBridge.cpp
        Private/GuiMemory.cpp
        Private/InputBridge.cpp
        Private/InspectorPanel.cpp
        Private/LayoutText.cpp
        Private/ToolPanels.cpp
        Private/ToolShell.cpp
    PUBLIC_DEPS Nexum::Debug Nexum::Platform Nexum::Render Nexum::Time imgui::imgui
    PRIVATE_DEPS Nexum::Core)

# The mark of the shell (CA-03 of slice 5), whose text the top-level CMakeLists.txt sets.
target_compile_definitions(nexum_authoring PRIVATE NEXUM_AUTHORING_SHELL_MARK="${nexum_authoring_shell_mark}")

add_subdirectory(Tests)
