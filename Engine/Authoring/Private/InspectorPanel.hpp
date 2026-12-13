#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include "Nexum/Authoring/Inspector.hpp"
#include "Nexum/Authoring/Panel.hpp"
#include "Nexum/Authoring/Selection.hpp"
#include "Nexum/Core/Result.hpp"

namespace nexum::authoring {

// The kinds of thing that the shell chooses, each with the title that the Inspector shows and its inspector,
// when it has one (CA-09 of slice 5). It holds a fixed number of kinds: adding one asks for the memory of its
// title once.
class SelectionKinds {
public:
    static constexpr std::size_t kCapacity = 32;

    // Whether a kind of that title fits: returns an error with the reason for an empty title and when the
    // kinds are full.
    [[nodiscard]] core::Result<void> CheckRoom(std::string_view title) const;

    // Adds a kind that CheckRoom took, with its inspector or none, and returns its index.
    [[nodiscard]] std::uint8_t Add(std::string_view title, std::unique_ptr<Inspector> inspector);

    [[nodiscard]] std::size_t Count() const noexcept { return m_count; }

    // The title of the kind of that index, ended by a null byte for ImGui.
    [[nodiscard]] const char* Title(std::size_t index) const noexcept;

    // The inspector of the kind of that index, or none.
    [[nodiscard]] Inspector* InspectorOf(std::size_t index) const noexcept;

private:
    struct Slot {
        std::string title;
        std::unique_ptr<Inspector> inspector;
    };

    std::array<Slot, kCapacity> m_slots;
    std::size_t m_count = 0;
};

// The Inspector panel of the shell: it shows the one choice with the inspector of its kind, or says that
// nothing is chosen, or that the kind has no inspector. It reads the choice and the kinds of the shell, which
// outlive it.
class InspectorPanel final : public Panel {
public:
    // The fixed name of the panel, and its text in the Tools menu, in the language of the people who use the
    // tools (specs/0005-imgui/spec.md).
    static constexpr std::string_view kName = "Inspector";
    static constexpr std::string_view kTitle = "Inspetor";
    // What the panel says without a choice.
    static constexpr const char* kNothingChosen = "Nada foi escolhido.";

    InspectorPanel(const Selection& selection, const SelectionKinds& kinds) noexcept
        : m_selection(&selection), m_kinds(&kinds) {}

    void Draw() override;

private:
    const Selection* m_selection;
    const SelectionKinds* m_kinds;
};

} // namespace nexum::authoring
