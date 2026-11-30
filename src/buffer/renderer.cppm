export module chiz:buffer.renderer;

import std;
import :core.error;
import :core.geometry;
import :core.style;
import :terminal.backend;
import :app.focus;
import :buffer;

export namespace chiz {

struct RenderStats {
    std::size_t cells_updated = 0;
    std::size_t bytes_written = 0;
    bool full_redraw = false;

    [[nodiscard]] constexpr bool operator==(const RenderStats&) const noexcept = default;
};

/// Double-buffered differential ANSI renderer.
/// Reuses an internal output byte buffer across frames and flushes each frame in a single write().
class DiffRenderer {
public:
    DiffRenderer() {
        out_buf_.reserve(16384uz);
    }

    /// Prepares the back buffer for a new frame of the given terminal dimensions.
    [[nodiscard]] Viewport begin_frame(
        Size size,
        Style clear_style = {},
        HitMap* hit_map = nullptr
    );

    /// Forces the next end_frame() to redraw all cells regardless of front buffer state.
    void invalidate() noexcept {
        needs_full_redraw_ = true;
    }

    /// Sets the 0-based terminal screen row where row 0 of this renderer is anchored (used for Inline mode).
    void set_origin_row(std::uint16_t row) noexcept {
        if (origin_row_ != row) {
            origin_row_ = row;
            needs_full_redraw_ = true;
        }
    }

    [[nodiscard]] std::uint16_t origin_row() const noexcept {
        return origin_row_;
    }

    /// Diffs front vs. back buffer, emits minimal ANSI escapes, and flushes once to `backend`.
    template <TerminalBackend B>
    [[nodiscard]] Result<RenderStats> end_frame(B& backend) {
        const bool was_full = needs_full_redraw_;
        const std::size_t updated = build_diff_payload(backend.capabilities());

        if (out_buf_.empty()) {
            front_.swap(back_);
            needs_full_redraw_ = false;
            return RenderStats{0, 0, was_full};
        }

        auto write_res = backend.write_all(out_buf_);
        if (!write_res) {
            return std::unexpected{std::move(write_res.error())};
        }

        const std::size_t bytes = out_buf_.size();
        front_.swap(back_);
        needs_full_redraw_ = false;
        return RenderStats{updated, bytes, was_full};
    }

    [[nodiscard]] const Buffer& front_buffer() const noexcept { return front_; }
    [[nodiscard]] const Buffer& back_buffer() const noexcept { return back_; }

private:
    std::size_t build_diff_payload(Capabilities caps);

    Buffer front_{};
    Buffer back_{};
    std::string out_buf_{};
    std::uint16_t origin_row_ = 0;
    bool needs_full_redraw_ = true;
};

} // namespace chiz
