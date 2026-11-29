export module chiz:widgets.base;

import std;
import :core.geometry;
import :core.style;
import :text;
import :buffer;
import :layout.constraint;
import :layout.flex;

export namespace chiz {

/// Compile-time contract for all declarative chiz widgets.
template <typename W>
concept Widget = requires(const W& widget, Viewport& vp) {
    { widget.render(vp) } -> std::same_as<void>;
};

/// Optional extension allowing a widget to report its intrinsic preferred size for Constraint::auto_size().
template <typename W>
concept MeasurableWidget = Widget<W> && requires(const W& widget, Size available) {
    { widget.measure(available) } -> std::same_as<Size>;
};

template <Widget W>
[[nodiscard]] Size measure_widget(const W& widget, Size available) {
    if constexpr (MeasurableWidget<W>) {
        return widget.measure(available);
    } else {
        return Size{0, 0};
    }
}

/// Value-semantic, copyable type-erased Widget wrapper for heterogeneous MVU view trees.
class AnyWidget {
public:
    AnyWidget() = default;

    template <Widget W>
        requires (!std::same_as<std::remove_cvref_t<W>, AnyWidget>)
    AnyWidget(W&& widget)
        : impl_{std::make_shared<Model<std::remove_cvref_t<W>>>(std::forward<W>(widget))} {}

    [[nodiscard]] bool empty() const noexcept { return impl_ == nullptr; }

    [[nodiscard]] Size measure(Size available) const {
        return impl_ ? impl_->measure(available) : Size{0, 0};
    }

    void render(Viewport& vp) const {
        if (impl_) {
            impl_->render(vp);
        }
    }

private:
    struct Concept {
        virtual ~Concept() = default;
        [[nodiscard]] virtual Size measure(Size available) const = 0;
        virtual void render(Viewport& vp) const = 0;
    };

    template <Widget W>
    struct Model final : Concept {
        W value;

        template <typename U>
        explicit Model(U&& v) : value(std::forward<U>(v)) {}

        [[nodiscard]] Size measure(Size available) const override {
            return measure_widget(value, available);
        }

        void render(Viewport& vp) const override {
            value.render(vp);
        }
    };

    std::shared_ptr<const Concept> impl_{};
};

static_assert(MeasurableWidget<AnyWidget>);

/// Empty space-filling widget (optionally painted with a background style).
struct Spacer : StyledMixin {
    [[nodiscard]] Size measure(Size) const noexcept { return Size{0, 0}; }
    void render(Viewport& vp) const;
};

static_assert(MeasurableWidget<Spacer>);

struct StackChild {
    AnyWidget widget{};
    Constraint constraint = Constraint::fill();
};

/// Declarative flex container rendering children horizontally or vertically.
class Stack : public StyledMixin {
public:
    explicit Stack(Direction dir) noexcept : direction_{dir} {}

    template <typename Self>
    [[nodiscard]] constexpr auto&& gap(this Self&& self, std::uint16_t cells) noexcept {
        self.gap_ = cells;
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& padding(this Self&& self, Padding pad) noexcept {
        self.padding_ = pad;
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& justify(this Self&& self, Justify mode) noexcept {
        self.justify_ = mode;
        return std::forward<Self>(self);
    }

    template <typename Self, Widget W>
    [[nodiscard]] auto&& child(
        this Self&& self,
        W&& widget,
        Constraint constraint = Constraint::fill()
    ) {
        self.children_.push_back(StackChild{AnyWidget{std::forward<W>(widget)}, constraint});
        return std::forward<Self>(self);
    }

    [[nodiscard]] Size measure(Size available) const;
    void render(Viewport& vp) const;

private:
    Direction direction_ = Direction::Vertical;
    std::uint16_t gap_ = 0;
    Padding padding_{};
    Justify justify_ = Justify::Start;
    std::vector<StackChild> children_{};
};

struct HStack : Stack {
    HStack() noexcept : Stack{Direction::Horizontal} {}
};

struct VStack : Stack {
    VStack() noexcept : Stack{Direction::Vertical} {}
};

static_assert(MeasurableWidget<HStack>);
static_assert(MeasurableWidget<VStack>);

/// Layered overlay container rendering children back-to-front (ideal for modals, toasts, tooltips).
class ZStack {
public:
    struct Layer {
        AnyWidget widget{};
        std::optional<Size> fixed_size{};
        Alignment horizontal = Alignment::Center;
        Align vertical = Align::Center;
    };

    template <typename Self, Widget W>
    [[nodiscard]] auto&& layer(this Self&& self, W&& widget) {
        self.layers_.push_back(Layer{AnyWidget{std::forward<W>(widget)}, std::nullopt});
        return std::forward<Self>(self);
    }

    template <typename Self, Widget W>
    [[nodiscard]] auto&& centered(this Self&& self, W&& widget, Size popup_size) {
        self.layers_.push_back(Layer{
            AnyWidget{std::forward<W>(widget)},
            popup_size,
            Alignment::Center,
            Align::Center
        });
        return std::forward<Self>(self);
    }

    template <typename Self, Widget W>
    [[nodiscard]] auto&& anchored(
        this Self&& self,
        W&& widget,
        Size box_size,
        Alignment horizontal,
        Align vertical
    ) {
        self.layers_.push_back(Layer{
            AnyWidget{std::forward<W>(widget)},
            box_size,
            horizontal,
            vertical
        });
        return std::forward<Self>(self);
    }

    void render(Viewport& vp) const;

private:
    std::vector<Layer> layers_{};
};

static_assert(Widget<ZStack>);

/// Declarative 2D grid widget container backed by GridLayout.
class Grid : public StyledMixin {
public:
    struct Entry {
        std::uint16_t row = 0;
        std::uint16_t col = 0;
        AnyWidget widget{};
    };

    template <typename Self>
    [[nodiscard]] auto&& rows(this Self&& self, std::initializer_list<Constraint> list) {
        self.layout_ = std::move(self.layout_).rows(list);
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] auto&& cols(this Self&& self, std::initializer_list<Constraint> list) {
        self.layout_ = std::move(self.layout_).cols(list);
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] auto&& row_gap(this Self&& self, std::uint16_t cells) noexcept {
        self.layout_ = std::move(self.layout_).row_gap(cells);
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] auto&& col_gap(this Self&& self, std::uint16_t cells) noexcept {
        self.layout_ = std::move(self.layout_).col_gap(cells);
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] auto&& padding(this Self&& self, Padding pad) noexcept {
        self.layout_ = std::move(self.layout_).padding(pad);
        return std::forward<Self>(self);
    }

    template <typename Self, Widget W>
    [[nodiscard]] auto&& cell(
        this Self&& self,
        std::uint16_t row,
        std::uint16_t col,
        W&& widget
    ) {
        self.entries_.push_back(Entry{row, col, AnyWidget{std::forward<W>(widget)}});
        return std::forward<Self>(self);
    }

    void render(Viewport& vp) const;

private:
    GridLayout layout_{};
    std::vector<Entry> entries_{};
};

static_assert(Widget<Grid>);

} // namespace chiz
