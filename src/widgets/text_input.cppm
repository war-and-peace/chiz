export module chiz:widgets.text_input;

import std;
import :core.geometry;
import :core.style;
import :text.grapheme;
import :buffer;
import :input.event;
import :widgets.base;
import :app.focus;

export namespace chiz {

/// Model-owned editing state for TextInput with grapheme-cluster-accurate cursor manipulation.
struct TextInputState {
    std::string value{};
    std::size_t cursor = 0; // Index in Unicode Extended Grapheme Clusters [0..grapheme_count()]

    [[nodiscard]] std::size_t grapheme_count() const;

    void set_value(std::string text);
    void insert_char(char32_t cp);
    void insert_text(std::string_view utf8);
    void backspace();
    void delete_forward();
    void delete_to_start();
    void delete_word_back();
    void move_left() noexcept;
    void move_right();
    void move_home() noexcept { cursor = 0; }
    void move_end();
    void clear() noexcept { value.clear(); cursor = 0; }

    /// Applies standard editing keys and PasteEvents; returns true if state changed.
    bool handle_event(const Event& ev);
};

/// Single-line grapheme-aware text input widget with horizontal auto-scrolling and cursor highlight.
class TextInput : public StyledMixin {
public:
    explicit TextInput(const TextInputState& state) noexcept : state_{&state} {}

    template <typename Self>
    constexpr auto&& id(this Self&& self, WidgetId wid) noexcept {
        self.id_ = wid;
        return std::forward<Self>(self);
    }

    template <typename Self>
    auto&& placeholder(this Self&& self, std::string_view text) {
        self.placeholder_ = std::string{text};
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& focused(this Self&& self, bool value) noexcept {
        self.focused_ = value;
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& cursor_style(this Self&& self, Style s) noexcept {
        self.cursor_style_ = s;
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& placeholder_style(this Self&& self, Style s) noexcept {
        self.placeholder_style_ = s;
        return std::forward<Self>(self);
    }

    [[nodiscard]] Size measure(Size available) const noexcept;
    void render(Viewport& vp) const;

private:
    const TextInputState* state_ = nullptr;
    WidgetId id_{};
    std::string placeholder_{};
    bool focused_ = false;
    std::optional<Style> cursor_style_{};
    std::optional<Style> placeholder_style_{};
};

static_assert(MeasurableWidget<TextInput>);

} // namespace chiz
