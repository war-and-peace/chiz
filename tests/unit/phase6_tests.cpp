#include <catch2/catch_test_macros.hpp>

import std;
import chiz;

using namespace chiz;
using namespace chiz::literals;

TEST_CASE("OSC 52 clipboard encoding follows RFC 4648 Base64", "[terminal][osc]") {
    REQUIRE(base64_encode("") == "");
    REQUIRE(base64_encode("f") == "Zg==");
    REQUIRE(base64_encode("fo") == "Zm8=");
    REQUIRE(base64_encode("foo") == "Zm9v");
    REQUIRE(base64_encode("foob") == "Zm9vYg==");
    REQUIRE(base64_encode("fooba") == "Zm9vYmE=");
    REQUIRE(base64_encode("foobar") == "Zm9vYmFy");

    MemoryBackend backend{{10, 2}};
    const auto res = copy_to_clipboard(backend, "chiz");
    REQUIRE(res.has_value());
    REQUIRE(backend.last_write() == "\x1b]52;c;Y2hpeg==\x1b\\");
}

TEST_CASE("OSC 8 hyperlinks emit cleanly, diff URL changes, and honor Capabilities", "[buffer][osc]") {
    MemoryBackend backend{{20, 1}, Capabilities{.synchronized_output = false, .hyperlinks = true}};
    DiffRenderer renderer;

    // Frame 1: Render Hyperlink widget
    {
        auto vp = renderer.begin_frame(backend.size());
        Hyperlink{"chiz", "https://example.com"}.render(vp);
        const auto stats = renderer.end_frame(backend);
        REQUIRE(stats.has_value());
        const auto out = backend.last_write();
        REQUIRE(out.find("\x1b]8;;https://example.com\x1b\\") != std::string_view::npos);
        REQUIRE(out.find("chiz") != std::string_view::npos);
        REQUIRE(out.find("\x1b]8;;\x1b\\") != std::string_view::npos);
    }

    // Frame 2: Same label, DIFFERENT URL -> diff engine must detect link change!
    {
        auto vp = renderer.begin_frame(backend.size());
        Hyperlink{"chiz", "https://github.com/war-and-peace/chiz"}.render(vp);
        const auto stats = renderer.end_frame(backend);
        REQUIRE(stats.has_value());
        REQUIRE(stats->cells_updated == 4uz);
        REQUIRE(
            backend.last_write().find("\x1b]8;;https://github.com/war-and-peace/chiz\x1b\\")
            != std::string_view::npos
        );
    }

    // Capabilities::hyperlinks == false suppresses OSC 8 escapes cleanly
    {
        MemoryBackend plain_backend{{10, 1}, Capabilities{.synchronized_output = false, .hyperlinks = false}};
        DiffRenderer plain_renderer;
        auto vp = plain_renderer.begin_frame(plain_backend.size());
        Hyperlink{"link", "https://example.com"}.render(vp);
        REQUIRE(plain_renderer.end_frame(plain_backend).has_value());
        REQUIRE(plain_backend.last_write().find("\x1b]8;") == std::string_view::npos);
    }
}

TEST_CASE("Theme presets, flat_map customization, and ColorSupport downgrade", "[core][theme]") {
    const Theme mocha = Theme::catppuccin_mocha();
    const Theme latte = Theme::catppuccin_latte();
    const Theme nord  = Theme::nord();
    const Theme hc    = Theme::high_contrast();

    REQUIRE(mocha.name() == "catppuccin-mocha");
    REQUIRE(latte.name() == "catppuccin-latte");
    REQUIRE(nord.name() == "nord");
    REQUIRE(hc.name() == "high-contrast");
    REQUIRE(mocha.size() == 12uz);

    const Theme custom = Theme::catppuccin_mocha()
        .set(ThemeToken::Accent, Style{}.with_fg("#ff0000"_rgb).bold());
    REQUIRE(custom.fg(ThemeToken::Accent) == "#ff0000"_rgb);

    const Theme d256 = custom.downgraded(ColorSupport::Ansi256);
    REQUIRE(d256.fg(ThemeToken::Accent).kind == Color::Kind::Indexed256);
    REQUIRE(d256.fg(ThemeToken::Accent).index() == 196);

    const Theme d16 = custom.downgraded(ColorSupport::Ansi16);
    REQUIRE(d16.fg(ThemeToken::Accent).kind == Color::Kind::Ansi16);
    REQUIRE(d16.fg(ThemeToken::Accent) == Color::bright_red());

    const Theme dnone = custom.downgraded(ColorSupport::None);
    REQUIRE(dnone.fg(ThemeToken::Accent).is_default());
    REQUIRE(dnone.style(ThemeToken::Accent).has(Modifier::Bold));
}

TEST_CASE("VtParser survives 250,000 randomized adversarial bytes under ASan", "[input][fuzz]") {
    VtParser parser;
    std::mt19937_64 rng{0xC0FFEE23ULL};

    constexpr std::array<std::string_view, 12> kSnippets{
        "\x1b[",
        "\x1b[<",
        "\x1b[200~",
        "\x1b[201~",
        "\x1bO",
        "\x1b[105;5:2u",
        "\x1b[<64;999;999M",
        "\x1b[999999999999999~",
        "\xF0\x9F\x9A\x80",
        "\xFF\xFE\x80",
        "\x1b",
        ";:Mm~uABCD",
    };

    std::string stream;
    stream.reserve(256000uz);
    while (stream.size() < 250000uz) {
        const auto roll = rng() % 100U;
        if (roll < 35U) {
            stream.append(kSnippets[rng() % kSnippets.size()]);
        } else {
            stream.push_back(static_cast<char>(rng() & 0xFFU));
        }
    }

    // Feed in random 1..17-byte chunks to hammer every state boundary.
    std::vector<Event> events;
    std::size_t pos = 0;
    std::size_t total_events = 0;
    while (pos < stream.size()) {
        const std::size_t chunk = std::min<std::size_t>(1uz + (rng() % 17uz), stream.size() - pos);
        events.clear();
        parser.feed(std::string_view{stream}.substr(pos, chunk), events);
        if (parser.has_pending_escape() && (rng() % 4U == 0U)) {
            parser.flush_pending_escape(events);
        }
        total_events += events.size();
        pos += chunk;
    }

    // After resetting and feeding a clean key, parser must still be 100% responsive.
    parser.reset();
    events.clear();
    parser.feed("Z", events);
    REQUIRE(total_events > 0uz);
    REQUIRE(events.size() == 1uz);
    REQUIRE(std::get<KeyEvent>(events[0]).is_char(U'Z'));
}
