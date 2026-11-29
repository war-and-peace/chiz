module chiz;

import std;

namespace chiz {

namespace {

/// Distributes `extra` integer units across indices with positive `weights` using
/// largest-remainder (Hamilton) method so sum(added) == extra with zero rounding drift.
void distribute_weighted(
    std::vector<std::uint32_t>& sizes,
    const std::vector<std::uint32_t>& weights,
    std::uint32_t extra
) {
    if (extra == 0U) {
        return;
    }

    std::uint64_t total_weight = 0;
    for (const auto w : weights) {
        total_weight += w;
    }
    if (total_weight == 0U) {
        return;
    }

    struct RemEntry {
        std::size_t idx;
        std::uint64_t rem;
    };
    std::vector<RemEntry> remainders;
    remainders.reserve(weights.size());

    std::uint32_t distributed = 0;
    for (std::size_t i = 0; i < weights.size(); ++i) {
        if (weights[i] == 0U) {
            continue;
        }
        const std::uint64_t num = static_cast<std::uint64_t>(extra) * weights[i];
        const auto share = static_cast<std::uint32_t>(num / total_weight);
        const std::uint64_t rem = num % total_weight;
        sizes[i] += share;
        distributed += share;
        remainders.push_back(RemEntry{i, rem});
    }

    // Award remaining 1-cell fractions to the slots with the largest remainders (stable by index).
    std::ranges::stable_sort(remainders, [](const RemEntry& a, const RemEntry& b) {
        return a.rem > b.rem;
    });

    const std::uint32_t leftover = extra - distributed;
    for (std::uint32_t k = 0; k < leftover && k < remainders.size(); ++k) {
        sizes[remainders[k].idx] += 1U;
    }
}

/// Shrinks `sizes` proportionally when sum(sizes) > available so sum(sizes) == available.
void shrink_to_fit(std::vector<std::uint32_t>& sizes, std::uint32_t available) {
    std::uint64_t total = 0;
    for (const auto s : sizes) {
        total += s;
    }
    if (total <= available) {
        return;
    }
    if (available == 0U) {
        std::ranges::fill(sizes, 0U);
        return;
    }

    std::vector<std::uint32_t> shrunk(sizes.size(), 0U);
    distribute_weighted(shrunk, sizes, available);
    sizes = std::move(shrunk);
}

} // namespace

std::vector<Rect> FlexLayout::split(
    Rect area,
    std::span<const std::uint16_t> intrinsic_sizes
) const {
    const std::size_t count = constraints_.size();
    std::vector<Rect> result(count, Rect{area.x, area.y, 0, 0});
    if (count == 0uz) {
        return result;
    }

    const Rect inner = area.inset(padding_);
    if (inner.empty()) {
        return result;
    }

    const bool horiz = (direction_ == Direction::Horizontal);
    const std::uint32_t axis_len = horiz ? inner.width : inner.height;

    const std::uint64_t total_gap_64 = static_cast<std::uint64_t>(gap_) * (count - 1uz);
    const std::uint32_t effective_gap_total = static_cast<std::uint32_t>(
        std::min<std::uint64_t>(total_gap_64, axis_len)
    );
    const std::uint32_t available = axis_len - effective_gap_total;

    std::vector<std::uint32_t> sizes(count, 0U);
    std::vector<std::uint32_t> fill_weights(count, 0U);
    std::vector<std::uint32_t> min_expand_weights(count, 0U);
    std::vector<std::uint32_t> max_caps(count, std::numeric_limits<std::uint32_t>::max());

    // Pass 1: Compute base sizes for non-Fill constraints.
    for (std::size_t i = 0; i < count; ++i) {
        const Constraint c = constraints_[i];
        switch (c.kind) {
            case Constraint::Kind::Fixed:
                sizes[i] = c.primary;
                break;
            case Constraint::Kind::Percent:
                sizes[i] = static_cast<std::uint32_t>(
                    (static_cast<std::uint64_t>(available) * c.primary + 50U) / 100U
                );
                break;
            case Constraint::Kind::Ratio:
                sizes[i] = static_cast<std::uint32_t>(
                    (static_cast<std::uint64_t>(available) * c.primary) / c.secondary
                );
                break;
            case Constraint::Kind::Min:
                sizes[i] = c.primary;
                min_expand_weights[i] = 1U;
                break;
            case Constraint::Kind::Max:
                max_caps[i] = c.primary;
                fill_weights[i] = 1U;
                break;
            case Constraint::Kind::Fill:
                fill_weights[i] = c.primary;
                break;
            case Constraint::Kind::Auto:
                sizes[i] = (i < intrinsic_sizes.size()) ? intrinsic_sizes[i] : 0U;
                break;
        }
    }

    // Pass 2: Handle overflow (sum(base) > available) or distribute leftover space.
    std::uint64_t base_sum = 0;
    for (const auto s : sizes) {
        base_sum += s;
    }

    if (base_sum > available) {
        shrink_to_fit(sizes, available);
    } else {
        std::uint32_t remaining = available - static_cast<std::uint32_t>(base_sum);

        // Iteratively distribute across Fill/Max slots, respecting Max caps.
        while (remaining > 0U) {
            std::uint64_t active_weight = 0;
            for (const auto w : fill_weights) {
                active_weight += w;
            }
            if (active_weight == 0U) {
                break;
            }

            std::vector<std::uint32_t> proposed = sizes;
            distribute_weighted(proposed, fill_weights, remaining);

            bool capped_any = false;
            std::uint32_t added_total = 0;
            for (std::size_t i = 0; i < count; ++i) {
                if (proposed[i] > max_caps[i]) {
                    proposed[i] = max_caps[i];
                    fill_weights[i] = 0U;
                    capped_any = true;
                }
                added_total += (proposed[i] - sizes[i]);
            }

            sizes = std::move(proposed);
            remaining -= added_total;
            if (!capped_any) {
                break;
            }
        }

        // If still remaining and there are Min slots (and no Fill slots consumed it), expand Min slots.
        if (remaining > 0U) {
            distribute_weighted(sizes, min_expand_weights, remaining);
        }
    }

    // Pass 3: Compute positions with gap and justification.
    std::uint32_t used_cells = 0;
    for (const auto s : sizes) {
        used_cells += s;
    }

    const std::uint32_t base_gaps = (count > 1uz)
        ? static_cast<std::uint32_t>(std::min<std::uint64_t>(total_gap_64, axis_len - used_cells))
        : 0U;
    const std::uint32_t unused = (axis_len > used_cells + base_gaps)
        ? (axis_len - used_cells - base_gaps)
        : 0U;

    std::uint32_t lead_offset = 0;
    std::vector<std::uint32_t> slot_gaps(count > 1uz ? count - 1uz : 0uz, 0U);
    if (count > 1uz) {
        const std::vector<std::uint32_t> ones(count - 1uz, 1U);
        distribute_weighted(slot_gaps, ones, base_gaps);
    }

    switch (justify_) {
        case Justify::Start:
            break;
        case Justify::Center:
            lead_offset = unused / 2U;
            break;
        case Justify::End:
            lead_offset = unused;
            break;
        case Justify::SpaceBetween:
            if (count > 1uz && unused > 0U) {
                const std::vector<std::uint32_t> ones(count - 1uz, 1U);
                distribute_weighted(slot_gaps, ones, unused);
            }
            break;
        case Justify::SpaceAround:
            if (unused > 0U) {
                // Divide unused into 2*count half-slots: 1 before first, 2 between items, 1 after last.
                std::vector<std::uint32_t> spaces(count + 1uz, 0U);
                std::vector<std::uint32_t> weights(count + 1uz, 2U);
                weights.front() = 1U;
                weights.back() = 1U;
                distribute_weighted(spaces, weights, unused);
                lead_offset = spaces.front();
                for (std::size_t i = 0; i + 1uz < count; ++i) {
                    slot_gaps[i] += spaces[i + 1uz];
                }
            }
            break;
    }

    std::int32_t cursor = (horiz ? inner.left() : inner.top()) + static_cast<std::int32_t>(lead_offset);
    for (std::size_t i = 0; i < count; ++i) {
        const auto len = static_cast<std::uint16_t>(sizes[i]);
        if (horiz) {
            result[i] = Rect{
                static_cast<std::int16_t>(cursor),
                inner.y,
                len,
                inner.height
            };
        } else {
            result[i] = Rect{
                inner.x,
                static_cast<std::int16_t>(cursor),
                inner.width,
                len
            };
        }
        cursor += static_cast<std::int32_t>(len);
        if (i < slot_gaps.size()) {
            cursor += static_cast<std::int32_t>(slot_gaps[i]);
        }
    }

    return result;
}

GridAreas GridLayout::split(Rect area) const {
    const auto num_rows = static_cast<std::uint16_t>(row_constraints_.size());
    const auto num_cols = static_cast<std::uint16_t>(col_constraints_.size());
    std::vector<Rect> cells(static_cast<std::size_t>(num_rows) * num_cols, Rect{area.x, area.y, 0, 0});

    if (num_rows == 0 || num_cols == 0) {
        return GridAreas{num_rows, num_cols, std::move(cells)};
    }

    const Rect inner = area.inset(padding_);
    if (inner.empty()) {
        return GridAreas{num_rows, num_cols, std::move(cells)};
    }

    FlexLayout row_solver = FlexLayout::vertical().gap(row_gap_);
    for (const auto& c : row_constraints_) {
        row_solver = std::move(row_solver).add(c);
    }
    const auto row_rects = row_solver.split(inner);

    FlexLayout col_solver = FlexLayout::horizontal().gap(col_gap_);
    for (const auto& c : col_constraints_) {
        col_solver = std::move(col_solver).add(c);
    }

    for (std::uint16_t r = 0; r < num_rows; ++r) {
        const auto col_rects = col_solver.split(row_rects[r]);
        for (std::uint16_t c = 0; c < num_cols; ++c) {
            cells[static_cast<std::size_t>(r) * num_cols + c] = col_rects[c];
        }
    }

    return GridAreas{num_rows, num_cols, std::move(cells)};
}

} // namespace chiz
