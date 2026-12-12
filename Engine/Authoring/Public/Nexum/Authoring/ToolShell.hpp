#pragma once

#include <memory>

#include "Nexum/Debug/Logger.hpp"

namespace nexum::authoring {

// The shell of the authoring tools (docs/adr/0049-imgui-no-engine-authoring.md): the home of every tool of
// the development build, each one a panel drawn with Dear ImGui. It owns the context of ImGui, the place
// where ImGui keeps the state of its windows, and its API has no type of ImGui.
//
// The memory of ImGui is asked through the global new of C++, as the rest of the engine asks it, so the
// allocation counter of the tests sees it (INV-13). ImGui never writes a file of its own: the shell reads and
// writes what must be kept, at the moments it chooses, outside the frames (INV-06).
//
// ImGui keeps its current context and its memory functions in globals of its own, so a shell is used on the
// main thread, one at a time.
class ToolShell {
public:
    // Creates the context of ImGui and makes it the current one, then writes the mark of the shell in the
    // log, so the mark is in the bytes of every program that carries the shell (CA-03 of slice 5).
    explicit ToolShell(debug::Logger& log);

    ToolShell(ToolShell&& other) noexcept;
    ToolShell& operator=(ToolShell&& other) noexcept;
    ToolShell(const ToolShell&) = delete;
    ToolShell& operator=(const ToolShell&) = delete;
    // Destroys the context of ImGui, with all the memory it asked for.
    ~ToolShell();

private:
    struct State;

    std::unique_ptr<State> m_state;
};

} // namespace nexum::authoring
