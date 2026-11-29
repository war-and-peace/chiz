export module chiz:terminal.memory;

import std;
import :core.error;
import :core.geometry;
import :terminal.backend;

export namespace chiz {

/// Deterministic headless TerminalBackend for snapshot tests and benchmarks.
class MemoryBackend {
public:
    explicit MemoryBackend(Size size, Capabilities caps = {})
        : size_{size}, capabilities_{caps} {}

    [[nodiscard]] Size size() const noexcept {
        return size_;
    }

    [[nodiscard]] Capabilities capabilities() const noexcept {
        return capabilities_;
    }

    void resize(Size new_size) noexcept {
        size_ = new_size;
    }

    void set_capabilities(Capabilities caps) noexcept {
        capabilities_ = caps;
    }

    /// Injects a failure to test error propagation paths.
    void fail_next_write(Error err) {
        pending_error_ = std::move(err);
    }

    [[nodiscard]] Result<void> write_all(std::string_view data) {
        if (pending_error_.has_value()) {
            Error err = std::move(*pending_error_);
            pending_error_.reset();
            return std::unexpected{std::move(err)};
        }
        writes_.emplace_back(data);
        combined_.append(data);
        return {};
    }

    [[nodiscard]] std::size_t write_count() const noexcept {
        return writes_.size();
    }

    [[nodiscard]] std::span<const std::string> writes() const noexcept {
        return writes_;
    }

    [[nodiscard]] std::string_view last_write() const noexcept {
        if (writes_.empty()) {
            return {};
        }
        return writes_.back();
    }

    [[nodiscard]] std::string_view output() const noexcept {
        return combined_;
    }

    void clear_output() noexcept {
        writes_.clear();
        combined_.clear();
    }

private:
    Size size_{};
    Capabilities capabilities_{};
    std::vector<std::string> writes_{};
    std::string combined_{};
    std::optional<Error> pending_error_{};
};

static_assert(TerminalBackend<MemoryBackend>);

} // namespace chiz
