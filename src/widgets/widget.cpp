module chiz;

import std;

namespace chiz {

void Spacer::render(Viewport& vp) const {
    if (!style.bg.is_default() || style.add_modifiers != Modifier::None) {
        vp.fill(style);
    }
}

Size Stack::measure(Size available) const {
    const Rect inner = Rect::from_size(available).inset(padding_);
    if (inner.empty() || children_.empty()) {
        return Size{
            static_cast<std::uint16_t>(std::min<std::uint32_t>(padding_.horizontal(), available.width)),
            static_cast<std::uint16_t>(std::min<std::uint32_t>(padding_.vertical(), available.height))
        };
    }

    const bool horiz = (direction_ == Direction::Horizontal);
    std::uint32_t main_total = 0;
    std::uint16_t cross_max = 0;

    for (std::size_t i = 0; i < children_.size(); ++i) {
        if (i > 0) {
            main_total += gap_;
        }
        const auto& c = children_[i];
        const Size child_sz = c.widget.measure(inner.size());
        if (horiz) {
            const std::uint16_t w = (c.constraint.kind == Constraint::Kind::Fixed)
                ? c.constraint.primary
                : child_sz.width;
            main_total += w;
            cross_max = std::max(cross_max, child_sz.height);
        } else {
            const std::uint16_t h = (c.constraint.kind == Constraint::Kind::Fixed)
                ? c.constraint.primary
                : child_sz.height;
            main_total += h;
            cross_max = std::max(cross_max, child_sz.width);
        }
    }

    if (horiz) {
        return Size{
            static_cast<std::uint16_t>(std::min<std::uint32_t>(main_total + padding_.horizontal(), available.width)),
            static_cast<std::uint16_t>(std::min<std::uint32_t>(cross_max + padding_.vertical(), available.height))
        };
    }
    return Size{
        static_cast<std::uint16_t>(std::min<std::uint32_t>(cross_max + padding_.horizontal(), available.width)),
        static_cast<std::uint16_t>(std::min<std::uint32_t>(main_total + padding_.vertical(), available.height))
    };
}

void Stack::render(Viewport& vp) const {
    if (vp.empty()) {
        return;
    }

    if (!style.bg.is_default()) {
        vp.fill(style);
    }

    if (children_.empty()) {
        return;
    }

    const Rect local_bounds = Rect::from_size(vp.size());
    const Rect inner = local_bounds.inset(padding_);

    FlexLayout layout{direction_};
    layout = std::move(layout).gap(gap_).padding(padding_).justify(justify_);

    std::vector<std::uint16_t> intrinsics(children_.size(), 0);
    const bool horiz = (direction_ == Direction::Horizontal);

    for (std::size_t i = 0; i < children_.size(); ++i) {
        layout = std::move(layout).add(children_[i].constraint);
        if (children_[i].constraint.kind == Constraint::Kind::Auto) {
            const Size measured = children_[i].widget.measure(inner.size());
            intrinsics[i] = horiz ? measured.width : measured.height;
        }
    }

    const auto rects = layout.split(local_bounds, intrinsics);
    for (std::size_t i = 0; i < children_.size(); ++i) {
        if (!rects[i].empty()) {
            Viewport child_vp = vp.subview(rects[i]);
            children_[i].widget.render(child_vp);
        }
    }
}

void ZStack::render(Viewport& vp) const {
    if (vp.empty()) {
        return;
    }
    const Rect local_bounds = Rect::from_size(vp.size());
    for (const auto& l : layers_) {
        if (l.fixed_size.has_value()) {
            const Rect target = anchor_rect(local_bounds, *l.fixed_size, l.horizontal, l.vertical);
            if (!target.empty()) {
                Viewport sub = vp.subview(target);
                l.widget.render(sub);
            }
        } else {
            l.widget.render(vp);
        }
    }
}

void Grid::render(Viewport& vp) const {
    if (vp.empty()) {
        return;
    }
    if (!style.bg.is_default()) {
        vp.fill(style);
    }
    const Rect local_bounds = Rect::from_size(vp.size());
    const GridAreas areas = layout_.split(local_bounds);

    for (const auto& entry : entries_) {
        const Rect cell_rect = areas[entry.row, entry.col];
        if (!cell_rect.empty()) {
            Viewport cell_vp = vp.subview(cell_rect);
            entry.widget.render(cell_vp);
        }
    }
}

} // namespace chiz
