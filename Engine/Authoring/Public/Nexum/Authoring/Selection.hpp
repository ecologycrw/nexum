#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

namespace nexum::authoring {

class ToolShell;

// A kind of thing that the tools choose, such as a model or an animation of a game, as the shell gives it
// when the game adds the kind (ToolShell::AddSelectionKind). Only the shell makes one, so a kind is always
// one that a shell knows.
class SelectionKind {
public:
    // The place of the kind among those of its shell, counted from 0 in the order they were added.
    [[nodiscard]] constexpr std::size_t Index() const noexcept { return m_index; }

    [[nodiscard]] constexpr bool operator==(const SelectionKind& other) const noexcept = default;

private:
    friend class ToolShell;

    explicit constexpr SelectionKind(std::uint8_t index) noexcept : m_index(index) {}

    std::uint8_t m_index;
};

// A thing that is chosen: its kind, and a value that the game gives and reads, such as the number of an
// animation of the model that is open.
struct Selected {
    SelectionKind kind;
    std::uint64_t value = 0;
};

// The one choice of the shell (CA-09 of slice 5): what is chosen now, of any kind. A panel chooses without
// knowing who shows the choice, and the Inspector panel of the shell shows it with the inspector of its kind
// (ToolShell::AddSelectionKind). It is plain state, without anything of ImGui
// (docs/adr/0049-imgui-no-engine-authoring.md, item 4), so the program and the tests change and read it
// outside the frames too. Choosing asks for no memory (INV-13).
class Selection {
public:
    // Chooses the thing of `kind` whose value is `value`, in the place of what was chosen before, of any
    // kind.
    void Choose(SelectionKind kind, std::uint64_t value) noexcept {
        m_current = Selected{.kind = kind, .value = value};
    }

    // Leaves nothing chosen.
    void Clear() noexcept { m_current.reset(); }

    // What is chosen now, or nothing.
    [[nodiscard]] std::optional<Selected> Current() const noexcept { return m_current; }

private:
    std::optional<Selected> m_current;
};

} // namespace nexum::authoring
