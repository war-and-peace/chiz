export module chiz:widgets.text_area;

import std;
import :core.geometry;
import :core.style;
import :buffer;
import :input.event;
import :widgets.base;
import :widgets.controls;
import :app.focus;

export namespace chiz {

struct TextPos {
    std::size_t row = 0;
    std::size_t col = 0; // Grapheme cluster index on `row`

    [[nodiscard]] constexpr bool operator==(const TextPos&) const noexcept = default;
    [[nodiscard]] constexpr auto operator<=>(const TextPos&) const noexcept = default;
};

/// Model-owned multi-line text editing state with grapheme cursor, selection, and undo/redo.
class TextAreaState {
public:
    TextAreaState() : lines_{""} {}

    void set_text(std::string_view utf8);
    [[nodiscard]] std::string text() const;
    [[nodiscard]] std::span<const std::string> lines() const noexcept { return lines_; }
    [[nodiscard]] TextPos cursor() const noexcept { return cursor_; }
    [[nodiscard]] std::optional<TextPos> selection_anchor() const noexcept { return anchor_; }
    [[nodiscard]] bool has_selection() const noexcept {
        return anchor_.has_value() && *anchor_ != cursor_;
    }

    /// Returns ordered `(start, end)` bounds of the active selection, if any.
    [[nodiscard]] std::optional<std::pair<TextPos, TextPos>> selection_range() const noexcept;
    [[nodiscard]] std::string selected_text() const;

    void select_all();
    void clear_selection() noexcept { anchor_.reset(); }

    void insert_char(char32_t cp);
    void insert_newline();
    void insert_text(std::string_view utf8);
    void backspace();
    void delete_forward();
    bool delete_selection();

    void move_left(bool extend_selection = false);
    void move_right(bool extend_selection = false);
    void move_up(bool extend_selection = false);
    void move_down(bool extend_selection = false);
    void move_home(bool extend_selection = false);
    void move_end(bool extend_selection = false);

    bool undo();
    bool redo();
    [[nodiscard]] bool can_undo() const noexcept { return !undo_stack_.empty(); }
    [[nodiscard]] bool can_redo() const noexcept { return !redo_stack_.empty(); }

    /// Handles typing, Enter, Backspace/Delete, Shift+Arrows/Home/End, Ctrl+A/Z/Y, and PasteEvent.
    bool handle_event(const Event& ev);

private:
    struct Snapshot {
        std::vector<std::string> lines;
        TextPos cursor;
    };

    void push_undo();
    void begin_or_clear_selection(bool extend_selection) noexcept;
    void delete_selection_raw();
    void clamp_cursor();

    std::vector<std::string> lines_{""};
    TextPos cursor_{};
    std::optional<TextPos> anchor_{};
    std::vector<Snapshot> undo_stack_{};
    std::vector<Snapshot> redo_stack_{};
};

/// Multi-line grapheme-aware editor widget with line-number gutter, selection, and scrollbar.
class TextArea : public StyledMixin {
public:
    explicit TextArea(const TextAreaState& state) noexcept : state_{&state} {}

    template <typename Self>
    constexpr auto&& id(this Self&& self, WidgetId wid) noexcept {
        self.id_ = wid;
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& focused(this Self&& self, bool value) noexcept {
        self.focused_ = value;
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& show_line_numbers(this Self&& self, bool show) noexcept {
        self.show_line_numbers_ = show;
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& show_scrollbar(this Self&& self, bool show) noexcept {
        self.show_scrollbar_ = show;
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& cursor_style(this Self&& self, Style s) noexcept {
        self.cursor_style_ = s;
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& selection_style(this Self&& self, Style s) noexcept {
        self.selection_style_ = s;
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& gutter_style(this Self&& self, Style s) noexcept {
        self.gutter_style_ = s;
        return std::forward<Self>(self);
    }

    void render(Viewport& vp) const;

private:
    const TextAreaState* state_ = nullptr;
    WidgetId id_{};
    bool focused_ = false;
    bool show_line_numbers_ = true;
    bool show_scrollbar_ = true;
    std::optional<Style> cursor_style_{};
    std::optional<Style> selection_style_{};
    std::optional<Style> gutter_style_{};
};

static_assert(Widget<TextArea>);

} // namespace chiz
