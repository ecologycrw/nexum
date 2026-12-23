#include "DockingText.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <limits>
#include <optional>
#include <string>
#include <system_error>
#include <unordered_map>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>

namespace nexum::authoring {

namespace {

constexpr std::string_view kDockingHeader = "[Docking][Data]";
constexpr std::string_view kWindowHeaderStart = "[Window][";
constexpr std::string_view kDockField = "DockId=";
// The window of ImGui for what is drawn outside the others, which it makes in every frame.
constexpr const char* kFallbackWindow = "Debug##Default";
constexpr std::string_view kSpaceWord = "DockSpace";
constexpr std::string_view kNodeWord = "DockNode";
constexpr std::string_view kCenterField = " CentralNode=1";
// The fields without a value of their own, in the order ImGui writes them, after the split.
constexpr std::array<std::string_view, 6> kFlagFields{" NoResize=1",           kCenterField,
                                                      " NoTabBar=1",           " HiddenTabBar=1",
                                                      " NoWindowMenuButton=1", " NoCloseButton=1"};

constexpr std::size_t kIdDigits = 8;
constexpr int kHexadecimal = 16;
// The first line of an arrangement is the one of the shell, before the settings.
constexpr std::size_t kFirstSettingsLine = 2;

enum class Split : std::uint8_t { None, X, Y };

struct Extent {
    std::int16_t x = 0;
    std::int16_t y = 0;
};

// What a line of the docking says of its node.
struct NodeLine {
    std::uint32_t id = 0;
    // 0 for a node without a parent, whose size is its own; the size of the others is the one it asks for.
    std::uint32_t parent = 0;
    Extent size;
    Split split = Split::None;
    bool space = false;
    bool center = false;
};

// A node of the docking read so far.
struct Node {
    std::uint32_t id = 0;
    std::size_t line = 0;
    std::size_t depth = 1;
    // The place of the node without a parent at the top of its tree, which may be this one.
    std::size_t top = 0;
    Split split = Split::None;
    bool space = false;
    int children = 0;
    // The size of its children along its split, added.
    int childrenSize = 0;
    // Whether the tree has its center, kept only in the node at its top.
    bool treeHasCenter = false;
};

[[nodiscard]] std::string IdText(std::uint32_t id) {
    std::string text = "0x";
    for (std::size_t digit = kIdDigits; digit > 0; --digit) {
        text += "0123456789ABCDEF"[(id >> (4 * (digit - 1))) & 0x0FU];
    }
    return text;
}

[[nodiscard]] tl::unexpected<core::Error> LineError(std::size_t line, const std::string& reason) {
    return core::MakeError("the line " + std::to_string(line) + " of the arrangement " + reason);
}

// Takes `text` away from the start of `line`. False, and the line as it was, when it does not start with it.
[[nodiscard]] bool Take(std::string_view& line, std::string_view text) noexcept {
    if (!line.starts_with(text)) {
        return false;
    }
    line.remove_prefix(text.size());
    return true;
}

// Takes the spaces at the start of the line, and returns whether there were any.
bool TakeSpaces(std::string_view& line) noexcept {
    const std::size_t spaces = std::min(line.find_first_not_of(' '), line.size());
    line.remove_prefix(spaces);
    return spaces > 0;
}

// An identifier as ImGui writes it: "0x" and 8 uppercase hexadecimal digits, never 0, which means none.
[[nodiscard]] std::optional<std::uint32_t> TakeId(std::string_view& line) noexcept {
    if (!Take(line, "0x") || line.size() < kIdDigits) {
        return std::nullopt;
    }
    const std::string_view digits = line.substr(0, kIdDigits);
    const bool written = std::ranges::all_of(digits, [](char letter) {
        return (letter >= '0' && letter <= '9') || (letter >= 'A' && letter <= 'F');
    });
    std::uint32_t id = 0;
    std::from_chars(digits.data(), digits.data() + digits.size(), id, kHexadecimal);
    if (!written || id == 0) {
        return std::nullopt;
    }
    line.remove_prefix(kIdDigits);
    return id;
}

// A number as ImGui writes it: decimal, without zeros on the left, which its reader takes as octal, and in
// the 16 bits where ImGui keeps it.
[[nodiscard]] std::optional<std::int16_t> TakeNumber(std::string_view& line) {
    std::int16_t number = 0;
    const char* const begin = line.data();
    const auto [next, error] = std::from_chars(begin, begin + line.size(), number);
    if (error != std::errc{}) {
        return std::nullopt;
    }
    const auto size = static_cast<std::size_t>(next - begin);
    if (line.substr(0, size) != std::to_string(number)) {
        return std::nullopt;
    }
    line.remove_prefix(size);
    return number;
}

// Two numbers with a comma between them, after the name of their field.
[[nodiscard]] std::optional<Extent> TakeExtent(std::string_view& line, std::string_view field) {
    if (!Take(line, field)) {
        return std::nullopt;
    }
    const std::optional<std::int16_t> x = TakeNumber(line);
    if (!x || !Take(line, ",")) {
        return std::nullopt;
    }
    const std::optional<std::int16_t> y = TakeNumber(line);
    if (!y) {
        return std::nullopt;
    }
    return Extent{.x = *x, .y = *y};
}

// The place of the node: its parent and the size it asks for, or, without a parent, the window that holds it,
// when there is one, its corner and its size. False when the line has another thing there.
[[nodiscard]] bool TakePlace(std::string_view& line, NodeLine& node) {
    std::optional<Extent> size;
    if (Take(line, " Parent=")) {
        const std::optional<std::uint32_t> parent = TakeId(line);
        if (!parent) {
            return false;
        }
        node.parent = *parent;
        size = TakeExtent(line, " SizeRef=");
    } else {
        if (Take(line, " Window=") && !TakeId(line)) {
            return false;
        }
        if (!TakeExtent(line, " Pos=")) {
            return false;
        }
        size = TakeExtent(line, " Size=");
    }
    if (size) {
        node.size = *size;
    }
    return size.has_value();
}

// A line of the docking, when it is a node exactly as ImGui writes it, with any number of spaces before and
// after its first word.
[[nodiscard]] std::optional<NodeLine> ReadNodeLine(std::string_view line) {
    NodeLine node;
    TakeSpaces(line);
    node.space = Take(line, kSpaceWord);
    if ((!node.space && !Take(line, kNodeWord)) || !TakeSpaces(line) || !Take(line, "ID=")) {
        return std::nullopt;
    }
    const std::optional<std::uint32_t> id = TakeId(line);
    if (!id || !TakePlace(line, node)) {
        return std::nullopt;
    }
    node.id = *id;
    if (Take(line, " Split=X")) {
        node.split = Split::X;
    } else if (Take(line, " Split=Y")) {
        node.split = Split::Y;
    }
    for (const std::string_view field : kFlagFields) {
        const bool here = Take(line, field);
        node.center = node.center || (here && field == kCenterField);
    }
    if (Take(line, " Selected=") && !TakeId(line)) {
        return std::nullopt;
    }
    if (!line.empty()) {
        return std::nullopt;
    }
    return node;
}

// The nodes of a docking, each one checked against those before it.
class DockingTree {
public:
    explicit DockingTree(std::uint32_t background) noexcept : m_background(background) {}

    [[nodiscard]] core::Result<void> Add(const NodeLine& read, std::size_t line) {
        const std::string name = "the node " + IdText(read.id);
        if (m_places.contains(read.id)) {
            return LineError(line, "has " + name + " again");
        }
        if (read.id == m_background && !read.space) {
            return LineError(line, "has the background of the shell, " + IdText(read.id) +
                                       ", as a node that is not a space of docking");
        }
        Node node{
            .id = read.id, .line = line, .top = m_nodes.size(), .split = read.split, .space = read.space};
        if (core::Result<void> placed = read.parent == 0 ? CheckTop(read, line) : Hang(read, node); !placed) {
            return placed;
        }
        m_places.emplace(node.id, m_nodes.size());
        m_nodes.push_back(node);
        return read.center ? TakeCenter(node) : core::Result<void>{};
    }

    // What only the whole docking shows: each node that is split has its two children.
    [[nodiscard]] core::Result<void> CheckWhole() const {
        for (const Node& node : m_nodes) {
            if (node.split == Split::None) {
                continue;
            }
            const std::string name = "the node " + IdText(node.id);
            if (node.children != kChildrenOfSplit) {
                return LineError(node.line, "has " + name + ", which is split and has " +
                                                std::to_string(node.children) + " children, not 2");
            }
            if (node.childrenSize == 0) {
                return LineError(node.line, "has " + name + ", whose children have no size along its split");
            }
        }
        return {};
    }

private:
    static constexpr int kChildrenOfSplit = 2;

    [[nodiscard]] static core::Result<void> CheckTop(const NodeLine& read, std::size_t line) {
        if (read.size.x <= 0 || read.size.y <= 0) {
            return LineError(line, "has the node " + IdText(read.id) +
                                       " without a parent and with a size that is not positive");
        }
        return {};
    }

    // Keeps the center of the tree of a node, which is that node.
    [[nodiscard]] core::Result<void> TakeCenter(const Node& node) {
        const std::string name = "the node " + IdText(node.id);
        if (node.split != Split::None) {
            return LineError(node.line, "has " + name + ", which is a center and is split");
        }
        Node& top = m_nodes[node.top];
        if (!top.space) {
            return LineError(node.line, "has " + name + ", a center outside a space of docking");
        }
        if (top.treeHasCenter) {
            return LineError(node.line, "has " + name + ", the second center of its tree");
        }
        top.treeHasCenter = true;
        return {};
    }

    // Puts a node under its parent, which must come before it, be split and have room for one more child.
    [[nodiscard]] core::Result<void> Hang(const NodeLine& read, Node& node) {
        const std::string name = "the node " + IdText(read.id);
        if (read.space) {
            return LineError(node.line, "has " + name + ", a space of docking with a parent");
        }
        if (read.size.x < 0 || read.size.y < 0) {
            return LineError(node.line, "has " + name + " with a negative size");
        }
        const auto place = m_places.find(read.parent);
        if (place == m_places.end()) {
            return LineError(node.line, "has " + name + ", whose parent " + IdText(read.parent) +
                                            " does not come before it");
        }
        Node& parent = m_nodes[place->second];
        if (parent.split == Split::None) {
            return LineError(node.line,
                             "has " + name + ", whose parent " + IdText(parent.id) + " is not split");
        }
        if (parent.children == kChildrenOfSplit) {
            return LineError(node.line, "has " + name + ", the third child of " + IdText(parent.id));
        }
        if (parent.depth == kMaxDockingDepth) {
            return LineError(node.line,
                             "has " + name + " deeper than the limit of " + std::to_string(kMaxDockingDepth));
        }
        ++parent.children;
        parent.childrenSize += parent.split == Split::X ? read.size.x : read.size.y;
        node.depth = parent.depth + 1;
        node.top = parent.top;
        return {};
    }

    std::uint32_t m_background;
    std::vector<Node> m_nodes;
    // The place of each node in m_nodes, by its identifier.
    std::unordered_map<std::uint32_t, std::size_t> m_places;
};

[[nodiscard]] bool HasControlCharacter(std::string_view line) noexcept {
    constexpr unsigned char kFirstPrintable = 0x20;
    constexpr unsigned char kDelete = 0x7F;
    return std::ranges::any_of(line, [](char letter) {
        const auto unit = static_cast<unsigned char>(letter);
        return unit < kFirstPrintable || unit == kDelete;
    });
}

// The sections of the settings, by what the check looks for in their lines.
enum class Section : std::uint8_t { Docking, FallbackWindow, Other };

// The section that a line opens: the docking, a window or a table of ImGui or a panel of the shell. ImGui
// finds the kind of a section by the text up to the first "]", and a window by its name, and leaves out of
// both what comes before a "###": so only the whole texts of the kinds count, and the name of a window is
// compared as ImGui does.
[[nodiscard]] std::optional<Section> OpenedSection(std::string_view line, std::string_view panelSection) {
    if (line == kDockingHeader) {
        return Section::Docking;
    }
    if (!line.ends_with(']')) {
        return std::nullopt;
    }
    if (line.starts_with(kWindowHeaderStart)) {
        const std::string name(
            line.substr(kWindowHeaderStart.size(), line.size() - kWindowHeaderStart.size() - 1));
        return ImHashStr(name.c_str()) == ImHashStr(kFallbackWindow) ? Section::FallbackWindow
                                                                     : Section::Other;
    }
    if (line.starts_with("[Table][") || line.starts_with("[" + std::string(panelSection) + "][")) {
        return Section::Other;
    }
    return std::nullopt;
}

// Takes the next line away from the start of the text, without its end, which may have a carriage return.
[[nodiscard]] std::string_view TakeLine(std::string_view& text) noexcept {
    const std::size_t end = text.find('\n');
    std::string_view line = text.substr(0, end);
    text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
    if (line.ends_with('\r')) {
        line.remove_suffix(1);
    }
    return line;
}

} // namespace

core::Result<void> CheckDocking(std::string_view settings, std::string_view panelSection,
                                std::uint32_t background) {
    DockingTree tree(background);
    Section section = Section::Other;
    for (std::size_t number = kFirstSettingsLine; !settings.empty(); ++number) {
        const std::string_view line = TakeLine(settings);
        if (HasControlCharacter(line)) {
            return LineError(number, "has a control character");
        }
        if (line.empty() || line.starts_with(';')) {
            continue;
        }
        if (line.starts_with('[')) {
            const std::optional<Section> opened = OpenedSection(line, panelSection);
            if (!opened) {
                return LineError(number, "opens a section that the shell does not write");
            }
            section = *opened;
            continue;
        }
        if (section == Section::FallbackWindow && line.starts_with(kDockField)) {
            return LineError(number,
                             "docks the window " + std::string(kFallbackWindow) + ", which no one sees");
        }
        if (section != Section::Docking) {
            continue;
        }
        const std::optional<NodeLine> node = ReadNodeLine(line);
        if (!node) {
            return LineError(number, "is not a node of the docking as ImGui writes it");
        }
        if (core::Result<void> added = tree.Add(*node, number); !added) {
            return added;
        }
    }
    return tree.CheckWhole();
}

} // namespace nexum::authoring
