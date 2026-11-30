module chiz;

import std;

namespace chiz {

namespace {

constexpr std::size_t kMaxCsiLen = 64uz;
constexpr std::size_t kMaxOscLen = 256uz;
constexpr std::size_t kMaxPasteLen = 4uz * 1024uz * 1024uz;
constexpr std::string_view kPasteEndMarker = "\x1b[201~";

[[nodiscard]] std::optional<std::uint32_t> parse_uint(std::string_view sv) noexcept {
    if (sv.empty()) {
        return std::nullopt;
    }
    std::uint32_t value = 0;
    const auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), value);
    if (ec != std::errc{} || ptr != sv.data() + sv.size()) {
        return std::nullopt;
    }
    return value;
}

/// Splits a CSI parameter string on ';' into up to 4 segments.
[[nodiscard]] std::vector<std::string_view> split_params(std::string_view sv, char delim) {
    std::vector<std::string_view> parts;
    std::size_t start = 0;
    while (start <= sv.size()) {
        const auto pos = sv.find(delim, start);
        if (pos == std::string_view::npos) {
            parts.push_back(sv.substr(start));
            break;
        }
        parts.push_back(sv.substr(start, pos - start));
        start = pos + 1;
    }
    return parts;
}

/// Decodes xterm / Kitty 1-based modifier mask: bits = (mod - 1).
[[nodiscard]] constexpr KeyModifiers decode_csi_modifiers(std::uint32_t param) noexcept {
    if (param <= 1U) {
        return KeyModifiers::None;
    }
    const std::uint32_t bits = param - 1U;
    KeyModifiers mods = KeyModifiers::None;
    if ((bits & 1U) != 0U) mods |= KeyModifiers::Shift;
    if ((bits & 2U) != 0U) mods |= KeyModifiers::Alt;
    if ((bits & 4U) != 0U) mods |= KeyModifiers::Ctrl;
    if ((bits & 8U) != 0U) mods |= KeyModifiers::Super;
    return mods;
}

[[nodiscard]] constexpr KeyEventKind decode_kitty_event_kind(std::uint32_t param) noexcept {
    switch (param) {
        case 2U: return KeyEventKind::Repeat;
        case 3U: return KeyEventKind::Release;
        default: return KeyEventKind::Press;
    }
}

/// Parses optional `modifiers[:event_type]` sub-parameter field.
void parse_mod_and_kind(
    std::string_view field,
    KeyModifiers& mods,
    KeyEventKind& kind
) noexcept {
    const auto colon = field.find(':');
    const auto mod_sv = (colon == std::string_view::npos) ? field : field.substr(0, colon);
    if (const auto m = parse_uint(mod_sv)) {
        mods |= decode_csi_modifiers(*m);
    }
    if (colon != std::string_view::npos) {
        if (const auto k = parse_uint(field.substr(colon + 1))) {
            kind = decode_kitty_event_kind(*k);
        }
    }
}

[[nodiscard]] constexpr std::uint8_t utf8_sequence_length(std::uint8_t lead) noexcept {
    if ((lead & 0xE0U) == 0xC0U && lead >= 0xC2U) return 2;
    if ((lead & 0xF0U) == 0xE0U) return 3;
    if ((lead & 0xF8U) == 0xF0U && lead <= 0xF4U) return 4;
    return 0;
}

[[nodiscard]] constexpr char32_t decode_utf8_bytes(
    const std::array<std::uint8_t, 4>& buf,
    std::uint8_t len
) noexcept {
    switch (len) {
        case 2:
            return (static_cast<char32_t>(buf[0] & 0x1FU) << 6U)
                 | static_cast<char32_t>(buf[1] & 0x3FU);
        case 3:
            return (static_cast<char32_t>(buf[0] & 0x0FU) << 12U)
                 | (static_cast<char32_t>(buf[1] & 0x3FU) << 6U)
                 | static_cast<char32_t>(buf[2] & 0x3FU);
        case 4:
            return (static_cast<char32_t>(buf[0] & 0x07U) << 18U)
                 | (static_cast<char32_t>(buf[1] & 0x3FU) << 12U)
                 | (static_cast<char32_t>(buf[2] & 0x3FU) << 6U)
                 | static_cast<char32_t>(buf[3] & 0x3FU);
        default:
            return U'\uFFFD';
    }
}

[[nodiscard]] constexpr KeyCode tilde_code_to_key(std::uint32_t n) noexcept {
    switch (n) {
        case 1:  return KeyCode::Home;
        case 2:  return KeyCode::Insert;
        case 3:  return KeyCode::Delete;
        case 4:  return KeyCode::End;
        case 5:  return KeyCode::PageUp;
        case 6:  return KeyCode::PageDown;
        case 7:  return KeyCode::Home;
        case 8:  return KeyCode::End;
        case 11: return KeyCode::F1;
        case 12: return KeyCode::F2;
        case 13: return KeyCode::F3;
        case 14: return KeyCode::F4;
        case 15: return KeyCode::F5;
        case 17: return KeyCode::F6;
        case 18: return KeyCode::F7;
        case 19: return KeyCode::F8;
        case 20: return KeyCode::F9;
        case 21: return KeyCode::F10;
        case 23: return KeyCode::F11;
        case 24: return KeyCode::F12;
        default: return KeyCode::Unknown;
    }
}

} // namespace

void VtParser::reset() noexcept {
    state_ = State::Ground;
    pending_alt_ = false;
    expect_cpr_ = false;
    utf8_len_ = 0;
    utf8_expected_ = 0;
    csi_buf_.clear();
    osc_buf_.clear();
    paste_buf_.clear();
    responses_.clear();
}

void VtParser::flush_pending_escape(std::vector<Event>& out) {
    if (state_ == State::EscapePending) {
        out.emplace_back(KeyEvent{KeyCode::Escape});
        state_ = State::Ground;
    }
}

void VtParser::emit_control_byte(
    std::uint8_t byte,
    KeyModifiers extra_mods,
    std::vector<Event>& out
) {
    switch (byte) {
        case 0x00:
            out.emplace_back(KeyEvent{KeyCode::Char, U' ', KeyModifiers::Ctrl | extra_mods});
            return;
        case '\r':
        case '\n':
            out.emplace_back(KeyEvent{KeyCode::Enter, U'\0', extra_mods});
            return;
        case '\t':
            out.emplace_back(KeyEvent{KeyCode::Tab, U'\0', extra_mods});
            return;
        case 0x7F:
        case 0x08:
            out.emplace_back(KeyEvent{KeyCode::Backspace, U'\0', extra_mods});
            return;
        default:
            break;
    }

    if (byte >= 0x01U && byte <= 0x1AU) {
        const auto ch = static_cast<char32_t>('a' + (byte - 1U));
        out.emplace_back(KeyEvent{KeyCode::Char, ch, KeyModifiers::Ctrl | extra_mods});
    }
}

void VtParser::handle_ground_byte(std::uint8_t byte, std::vector<Event>& out) {
    if (byte == 0x1BU) {
        state_ = State::EscapePending;
        return;
    }
    if (byte < 0x20U || byte == 0x7FU) {
        emit_control_byte(byte, KeyModifiers::None, out);
        return;
    }
    if (byte < 0x80U) {
        out.emplace_back(KeyEvent{KeyCode::Char, static_cast<char32_t>(byte)});
        return;
    }

    const auto seq_len = utf8_sequence_length(byte);
    if (seq_len >= 2) {
        utf8_buf_[0] = byte;
        utf8_len_ = 1;
        utf8_expected_ = seq_len;
        pending_alt_ = false;
        state_ = State::Utf8;
    }
}

void VtParser::feed(std::string_view bytes, std::vector<Event>& out) {
    for (const char raw : bytes) {
        const auto byte = static_cast<std::uint8_t>(raw);

        switch (state_) {
            case State::Ground:
                handle_ground_byte(byte, out);
                break;

            case State::Utf8:
                if ((byte & 0xC0U) == 0x80U) {
                    utf8_buf_[utf8_len_++] = byte;
                    if (utf8_len_ == utf8_expected_) {
                        const char32_t cp = decode_utf8_bytes(utf8_buf_, utf8_len_);
                        const KeyModifiers mods = pending_alt_ ? KeyModifiers::Alt : KeyModifiers::None;
                        out.emplace_back(KeyEvent{KeyCode::Char, cp, mods});
                        pending_alt_ = false;
                        utf8_len_ = 0;
                        utf8_expected_ = 0;
                        state_ = State::Ground;
                    }
                } else {
                    // Aborted/malformed UTF-8 sequence: recover cleanly by re-dispatching byte.
                    pending_alt_ = false;
                    utf8_len_ = 0;
                    utf8_expected_ = 0;
                    state_ = State::Ground;
                    handle_ground_byte(byte, out);
                }
                break;

            case State::EscapePending:
                if (byte == '[') {
                    csi_buf_.clear();
                    state_ = State::Csi;
                } else if (byte == 'O') {
                    state_ = State::Ss3;
                } else if (byte == ']') {
                    osc_buf_.clear();
                    state_ = State::Osc;
                } else if (byte == 0x1BU) {
                    out.emplace_back(KeyEvent{KeyCode::Escape});
                    // Stay in EscapePending for the second ESC.
                } else if (byte < 0x20U || byte == 0x7FU) {
                    emit_control_byte(byte, KeyModifiers::Alt, out);
                    state_ = State::Ground;
                } else if (byte < 0x80U) {
                    out.emplace_back(KeyEvent{
                        KeyCode::Char,
                        static_cast<char32_t>(byte),
                        KeyModifiers::Alt
                    });
                    state_ = State::Ground;
                } else {
                    const auto seq_len = utf8_sequence_length(byte);
                    if (seq_len >= 2) {
                        utf8_buf_[0] = byte;
                        utf8_len_ = 1;
                        utf8_expected_ = seq_len;
                        pending_alt_ = true;
                        state_ = State::Utf8;
                    } else {
                        state_ = State::Ground;
                    }
                }
                break;

            case State::Csi:
                if (byte == 0x1BU) {
                    csi_buf_.clear();
                    state_ = State::EscapePending;
                } else if (byte >= 0x40U && byte <= 0x7EU) {
                    dispatch_csi(static_cast<char>(byte), out);
                    csi_buf_.clear();
                    if (state_ == State::Csi) {
                        state_ = State::Ground;
                    }
                } else if (byte >= 0x20U && byte <= 0x3FU) {
                    if (csi_buf_.size() < kMaxCsiLen) {
                        csi_buf_.push_back(static_cast<char>(byte));
                    }
                } else {
                    // Unexpected control byte inside CSI: abort cleanly.
                    csi_buf_.clear();
                    state_ = State::Ground;
                }
                break;

            case State::Ss3:
                dispatch_ss3(static_cast<char>(byte), out);
                state_ = State::Ground;
                break;

            case State::Osc:
                if (byte == 0x07U) { // BEL terminates OSC
                    dispatch_osc();
                    osc_buf_.clear();
                    state_ = State::Ground;
                } else if (byte == 0x1BU) {
                    state_ = State::OscEscape;
                } else if (byte >= 0x20U && byte < 0x7FU) {
                    if (osc_buf_.size() < kMaxOscLen) {
                        osc_buf_.push_back(static_cast<char>(byte));
                    }
                } else {
                    // Abort malformed OSC cleanly
                    osc_buf_.clear();
                    state_ = State::Ground;
                }
                break;

            case State::OscEscape:
                if (byte == '\\') { // ST (ESC \) terminates OSC
                    dispatch_osc();
                    osc_buf_.clear();
                    state_ = State::Ground;
                } else {
                    osc_buf_.clear();
                    state_ = State::Ground;
                    handle_ground_byte(byte, out);
                }
                break;

            case State::BracketedPaste:
                if (paste_buf_.size() < kMaxPasteLen) {
                    paste_buf_.push_back(static_cast<char>(byte));
                }
                if (paste_buf_.size() >= kPasteEndMarker.size() &&
                    std::string_view{paste_buf_}.ends_with(kPasteEndMarker)) {
                    paste_buf_.resize(paste_buf_.size() - kPasteEndMarker.size());
                    out.emplace_back(PasteEvent{std::move(paste_buf_)});
                    paste_buf_.clear();
                    state_ = State::Ground;
                }
                break;
        }
    }
}

void VtParser::dispatch_ss3(char final_byte, std::vector<Event>& out) {
    KeyCode code = KeyCode::Unknown;
    switch (final_byte) {
        case 'P': code = KeyCode::F1; break;
        case 'Q': code = KeyCode::F2; break;
        case 'R': code = KeyCode::F3; break;
        case 'S': code = KeyCode::F4; break;
        case 'A': code = KeyCode::Up; break;
        case 'B': code = KeyCode::Down; break;
        case 'C': code = KeyCode::Right; break;
        case 'D': code = KeyCode::Left; break;
        case 'H': code = KeyCode::Home; break;
        case 'F': code = KeyCode::End; break;
        default:  return;
    }
    out.emplace_back(KeyEvent{code});
}

void VtParser::dispatch_sgr_mouse(char final_byte, std::vector<Event>& out) {
    // Format: `<Cb;Cx;CyM` or `<Cb;Cx;Cym`
    const std::string_view body = std::string_view{csi_buf_}.substr(1);
    const auto parts = split_params(body, ';');
    if (parts.size() != 3uz) {
        return;
    }

    const auto cb_opt = parse_uint(parts[0]);
    const auto cx_opt = parse_uint(parts[1]);
    const auto cy_opt = parse_uint(parts[2]);
    if (!cb_opt || !cx_opt || !cy_opt || *cx_opt == 0U || *cy_opt == 0U) {
        return;
    }

    const std::uint32_t cb = *cb_opt;
    const Point pos{
        static_cast<std::int16_t>(std::min<std::uint32_t>(*cx_opt - 1U, 32767U)),
        static_cast<std::int16_t>(std::min<std::uint32_t>(*cy_opt - 1U, 32767U))
    };

    KeyModifiers mods = KeyModifiers::None;
    if ((cb & 4U) != 0U)  mods |= KeyModifiers::Shift;
    if ((cb & 8U) != 0U)  mods |= KeyModifiers::Alt;
    if ((cb & 16U) != 0U) mods |= KeyModifiers::Ctrl;

    const bool is_release = (final_byte == 'm');
    const bool is_motion = (cb & 32U) != 0U;
    const bool is_scroll = (cb & 64U) != 0U;
    const std::uint32_t low = cb & 3U;

    if (is_scroll) {
        MouseEventKind scroll_kind = MouseEventKind::ScrollUp;
        switch (low) {
            case 0U: scroll_kind = MouseEventKind::ScrollUp; break;
            case 1U: scroll_kind = MouseEventKind::ScrollDown; break;
            case 2U: scroll_kind = MouseEventKind::ScrollLeft; break;
            case 3U: scroll_kind = MouseEventKind::ScrollRight; break;
            default: break;
        }
        out.emplace_back(MouseEvent{pos, MouseButton::None, scroll_kind, mods});
        return;
    }

    MouseButton btn = MouseButton::None;
    switch (low) {
        case 0U: btn = MouseButton::Left; break;
        case 1U: btn = MouseButton::Middle; break;
        case 2U: btn = MouseButton::Right; break;
        case 3U: btn = MouseButton::None; break;
        default: break;
    }

    MouseEventKind kind = MouseEventKind::Down;
    if (is_release) {
        kind = MouseEventKind::Up;
    } else if (is_motion) {
        kind = (btn == MouseButton::None) ? MouseEventKind::Move : MouseEventKind::Drag;
    }

    out.emplace_back(MouseEvent{pos, btn, kind, mods});
}

void VtParser::dispatch_kitty_key(std::vector<Event>& out) {
    // Format: `codepoint[:shifted[:base]][;modifiers[:event_type]][;text]`
    const auto parts = split_params(csi_buf_, ';');
    if (parts.empty()) {
        return;
    }

    const auto key_parts = split_params(parts[0], ':');
    const auto cp_opt = parse_uint(key_parts[0]);
    if (!cp_opt) {
        return;
    }

    KeyModifiers mods = KeyModifiers::None;
    KeyEventKind kind = KeyEventKind::Press;
    if (parts.size() >= 2uz && !parts[1].empty()) {
        parse_mod_and_kind(parts[1], mods, kind);
    }

    const std::uint32_t cp = *cp_opt;
    switch (cp) {
        case 9U:
            out.emplace_back(KeyEvent{
                has_modifier(mods, KeyModifiers::Shift) ? KeyCode::BackTab : KeyCode::Tab,
                U'\0',
                mods,
                kind
            });
            return;
        case 13U:
            out.emplace_back(KeyEvent{KeyCode::Enter, U'\0', mods, kind});
            return;
        case 27U:
            out.emplace_back(KeyEvent{KeyCode::Escape, U'\0', mods, kind});
            return;
        case 127U:
            out.emplace_back(KeyEvent{KeyCode::Backspace, U'\0', mods, kind});
            return;
        default:
            break;
    }

    if (cp <= 0x10FFFFU) {
        out.emplace_back(KeyEvent{KeyCode::Char, static_cast<char32_t>(cp), mods, kind});
    }
}

void VtParser::dispatch_osc() {
    const auto sep = osc_buf_.find(';');
    if (sep == std::string::npos) {
        return;
    }
    const auto code_opt = parse_uint(std::string_view{osc_buf_}.substr(0, sep));
    if (!code_opt) {
        return;
    }
    const std::string_view payload = std::string_view{osc_buf_}.substr(sep + 1uz);

    if (*code_opt == 10U || *code_opt == 11U) {
        if (const auto color = parse_osc_rgb_spec(payload)) {
            responses_.push_back(TerminalResponse{
                .kind = (*code_opt == 10U)
                    ? TerminalResponse::Kind::ForegroundColor
                    : TerminalResponse::Kind::BackgroundColor,
                .position = {},
                .color = *color
            });
        }
    }
}

void VtParser::dispatch_csi(char final_byte, std::vector<Event>& out) {
    // SGR-1006 Mouse
    if (!csi_buf_.empty() && csi_buf_.front() == '<' && (final_byte == 'M' || final_byte == 'm')) {
        dispatch_sgr_mouse(final_byte, out);
        return;
    }

    // Kitty Keyboard Protocol (CSI u)
    if (final_byte == 'u') {
        dispatch_kitty_key(out);
        return;
    }

    // Focus reporting
    if (csi_buf_.empty() && final_byte == 'I') {
        out.emplace_back(FocusEvent{true});
        return;
    }
    if (csi_buf_.empty() && final_byte == 'O') {
        out.emplace_back(FocusEvent{false});
        return;
    }

    // Bracketed paste start (`\x1b[200~`)
    if (final_byte == '~' && csi_buf_ == "200") {
        paste_buf_.clear();
        state_ = State::BracketedPaste;
        return;
    }

    const auto parts = split_params(csi_buf_, ';');

    // Cursor Position Report: `\x1b[row;colR` (1-based)
    if (final_byte == 'R' && parts.size() == 2uz) {
        const auto row_opt = parse_uint(parts[0]);
        const auto col_opt = parse_uint(parts[1]);
        if (row_opt && col_opt && *row_opt >= 1U && *col_opt >= 1U &&
            (expect_cpr_ || *row_opt > 1U)) {
            responses_.push_back(TerminalResponse{
                .kind = TerminalResponse::Kind::CursorPosition,
                .position = Point{
                    static_cast<std::int16_t>(std::min<std::uint32_t>(*col_opt - 1U, 32767U)),
                    static_cast<std::int16_t>(std::min<std::uint32_t>(*row_opt - 1U, 32767U))
                },
                .color = Color::reset()
            });
            expect_cpr_ = false;
            return;
        }
    }

    KeyModifiers mods = KeyModifiers::None;
    KeyEventKind kind = KeyEventKind::Press;
    if (parts.size() >= 2uz && !parts[1].empty()) {
        parse_mod_and_kind(parts[1], mods, kind);
    }

    if (final_byte == '~') {
        if (parts.empty()) return;
        const auto n = parse_uint(parts[0]);
        if (!n) return;
        const KeyCode code = tilde_code_to_key(*n);
        if (code != KeyCode::Unknown) {
            out.emplace_back(KeyEvent{code, U'\0', mods, kind});
        }
        return;
    }

    KeyCode code = KeyCode::Unknown;
    switch (final_byte) {
        case 'A': code = KeyCode::Up; break;
        case 'B': code = KeyCode::Down; break;
        case 'C': code = KeyCode::Right; break;
        case 'D': code = KeyCode::Left; break;
        case 'H': code = KeyCode::Home; break;
        case 'F': code = KeyCode::End; break;
        case 'P': code = KeyCode::F1; break;
        case 'Q': code = KeyCode::F2; break;
        case 'R': code = KeyCode::F3; break;
        case 'S': code = KeyCode::F4; break;
        case 'Z':
            code = KeyCode::BackTab;
            mods |= KeyModifiers::Shift;
            break;
        default:
            return;
    }

    out.emplace_back(KeyEvent{code, U'\0', mods, kind});
}

} // namespace chiz
