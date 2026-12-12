// The shell of the authoring tools of slice 5: its context of ImGui, the files of ImGui turned off and the
// mark of the shell in the log. ImGui is used only through the single header of the module (ADR 0049).
#include <doctest/doctest.h>

#include <string_view>
#include <utility>

#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"

using nexum::authoring::ToolShell;
using nexum::debug::Logger;
using nexum::debug::LogLevel;
using nexum::test_support::MemoryLogSink;

TEST_CASE("[0005-CA-03] the shell writes its mark in the log when it starts") {
    MemoryLogSink sink;
    Logger log(sink);
    const ToolShell shell(log);

    REQUIRE(sink.Entries().size() == 1);
    CHECK(sink.Entries()[0].level == LogLevel::Info);
    CHECK(sink.Entries()[0].category == "authoring");
    CHECK(sink.Entries()[0].message == std::string_view{NEXUM_AUTHORING_SHELL_MARK});
}

TEST_CASE("[0005-CA-08] ImGui writes no file of its own, so the shell chooses when the arrangement is kept") {
    MemoryLogSink sink;
    Logger log(sink);
    const ToolShell shell(log);

    // Without a name, ImGui neither reads nor writes imgui.ini, which it would write during the frames, and
    // has no file for its log.
    const ImGuiIO& io = ImGui::GetIO();
    CHECK(io.IniFilename == nullptr);
    CHECK(io.LogFilename == nullptr);
}

TEST_CASE("the shell makes its context of ImGui the current one and destroys it at the end") {
    MemoryLogSink sink;
    Logger log(sink);
    REQUIRE(ImGui::GetCurrentContext() == nullptr);
    {
        const ToolShell shell(log);
        CHECK(ImGui::GetCurrentContext() != nullptr);
    }
    CHECK(ImGui::GetCurrentContext() == nullptr);
}

TEST_CASE("a moved shell keeps its context of ImGui, which is destroyed only once") {
    MemoryLogSink sink;
    Logger log(sink);
    ToolShell first(log);
    const ImGuiContext* const context = ImGui::GetCurrentContext();
    REQUIRE(context != nullptr);
    {
        const ToolShell second(std::move(first));
        CHECK(ImGui::GetCurrentContext() == context);
    }
    CHECK(ImGui::GetCurrentContext() == nullptr);
}
