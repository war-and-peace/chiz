export module chiz:widgets.palette;

import std;
import :core.geometry;
import :core.style;
import :buffer;
import :input.event;
import :widgets.base;
import :widgets.block;
import :widgets.text_input;
import :widgets.data;
import :app.focus;

export namespace chiz {

struct PaletteItem {
    std::string id{};
    std::string title{};
    std::string shortcut{};
};

struct FuzzyMatch {
    std::size_t item_index = 0;
    int score = 0;
    std::vector<std::size_t> matched_positions{}; // Grapheme indices in `title`
};

/// Case-insensitive fuzzy subsequence matcher rewarding consecutive runs,
/// word boundaries, and prefix matches.
[[nodiscard]] std::optional<FuzzyMatch> fuzzy_match(
    std::string_view query,
    std::string_view candidate,
    std::size_t item_index = 0
);

/// Model-owned state for CommandPalette (search query, selection, open flag).
struct CommandPaletteState {
    TextInputState query{};
    SelectionState selection{};
    bool open = false;

    void show() {
        open = true;
        query.clear();
        selection = SelectionState{};
    }

    void close() noexcept {
        open = false;
    }

    [[nodiscard]] std::vector<FuzzyMatch> filter(
        std::span<const PaletteItem> items
    ) const;

    /// Handles typing, Up/Down/Ctrl+N/Ctrl+P, Escape (closes), and Enter (returns selected item id).
    [[nodiscard]] std::optional<std::string> handle_event(
        const Event& ev,
        std::span<const PaletteItem> items
    );
};

/// Centered fuzzy-finder command palette overlay highlighting matched characters and shortcuts.
class CommandPalette : public StyledMixin {
public:
    CommandPalette(
        std::span<const PaletteItem> items,
        const CommandPaletteState& state
    ) noexcept : items_{items}, state_{&state} {}

    template <typename Self>
    constexpr auto&& id(this Self&& self, WidgetId wid) noexcept {
        self.id_ = wid;
        return std::forward<Self>(self);
    }

    template <typename Self>
    auto&& title(this Self&& self, std::string_view text) {
        self.title_ = std::string{text};
        return std::forward<Self>(self);
    }

    template <typename Self>
    auto&& placeholder(this Self&& self, std::string_view text) {
        self.placeholder_ = std::string{text};
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& size(this Self&& self, Size sz) noexcept {
        self.size_ = sz;
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& border_style(this Self&& self, Style s) noexcept {
        self.border_style_ = s;
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& highlight_style(this Self&& self, Style s) noexcept {
        self.highlight_style_ = s;
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& match_style(this Self&& self, Style s) noexcept {
        self.match_style_ = s;
        return std::forward<Self>(self);
    }

    void render(Viewport& vp) const;

private:
    std::span<const PaletteItem> items_{};
    const CommandPaletteState* state_ = nullptr;
    WidgetId id_{};
    std::string title_{" Command Palette "};
    std::string placeholder_{"Type to filter commands..."};
    Size size_{58, 14};
    std::optional<Style> border_style_{};
    std::optional<Style> highlight_style_{};
    std::optional<Style> match_style_{};
};

static_assert(Widget<CommandPalette>);

} // namespace chiz
