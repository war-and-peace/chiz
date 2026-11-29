# chiz

A modern, Linux-first **C++23 modular Terminal UI framework** built around Elm/MVU architecture, native `import std;`, zero-tearing differential ANSI rendering, and `epoll`-driven zero-idle-CPU event loops.

## Highlights

- **Pure C++23 Modules (`export module chiz;` + `import std;`)**: Built with CMake 4.5+ and Ninja; C library and Linux syscall headers are isolated inside `.cpp` implementation units so every `.cppm` interface stays header-free.
- **Purposeful C++23**: Deducing `this` fluent builders, multidimensional subscripting (`buf[y, x]`, `grid[r, c]`), `std::expected` monadic error handling, `std::generator` grapheme cluster iteration, `std::format_to` ANSI serialization, `std::ranges` (`views::zip`, `views::enumerate`), `std::move_only_function` async tasks, `std::flat_map` themes, and `consteval` `"#rrggbb"_rgb` / `"widget"_id` literals.
- **Elm / MVU Runtime**: Declarative `view(ctx)` + `on_event(ev, ctx)` + `update(msg) -> Command<Msg>`, off-thread `std::jthread` async commands waking `epoll` via `eventfd`, kernel `timerfd` subscriptions, z-ordered `HitMap` mouse hit-testing, `FocusManager` (`Tab` / `Shift+Tab` & click-to-focus), and a deterministic headless `TestHarness<App>`.
- **Unicode & Modern Terminal Protocols**: Extended grapheme clusters (UAX #29) & East Asian display width (UAX #11) via `utf8proc`, Synchronized Output (`DECSET 2026`), Kitty Keyboard Protocol (`CSI u`), SGR-1006 mouse tracking, bracketed paste, focus events, OSC 8 clickable hyperlinks, OSC 52 clipboard copy, and crash-safe RAII raw-mode restoration.
- **Widgets & Layouts**: `FlexLayout`, `GridLayout`, `HStack`, `VStack`, `ZStack`, `Grid`, `Block`, `Paragraph`, `Rule`, 1/8th-block `Gauge`, `Hyperlink`, `Button`, `Checkbox`, `Tabs`, `Scrollbar`, draggable `SplitPane`, `Modal`, grapheme-aware `TextInput`, and virtualized `List` & `Table`.

## Requirements

- **Linux** (uses `termios`, `epoll`, `signalfd`, `eventfd`, `timerfd`, `ioctl`)
- **GCC 15.2+** (or Clang 19+ with `libstdc++`/`libc++` module metadata)
- **CMake 4.5+** & **Ninja 1.11+**

Dependencies (`utf8proc` v2.10.0 and `Catch2` v3.8.1 for tests) are fetched automatically via CMake `FetchContent`.

## Build & Test

```bash
# Debug build with AddressSanitizer
cmake --preset debug
cmake --build --preset debug
ctest --preset debug

# Release build (-O3) + benchmarks
cmake --preset release
cmake --build --preset release
ctest --preset release
./build/release/chiz_bench
```

## Installing & Consuming `chiz`

### Via `cmake --install` + `find_package(chiz)`

```bash
cmake --install build/release --prefix /usr/local
```

```cmake
cmake_minimum_required(VERSION 4.5)
project(my_tui LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(chiz 0.1 REQUIRED)

add_executable(my_tui main.cpp)
target_link_libraries(my_tui PRIVATE chiz::chiz)
set_target_properties(my_tui PROPERTIES CXX_SCAN_FOR_MODULES ON)
```

### Via `FetchContent`

```cmake
include(FetchContent)
FetchContent_Declare(
    chiz
    GIT_REPOSITORY https://github.com/war-and-peace/chiz.git
    GIT_TAG main
)
FetchContent_MakeAvailable(chiz)
target_link_libraries(my_tui PRIVATE chiz::chiz)
```

## Examples

| Binary | Description |
| :--- | :--- |
| `chiz_smoke` | Minimal `import chiz;` core geometry, color, style & `Result<T>` smoke check |
| `chiz_input_inspector` | Live raw-mode terminal inspector (keys, Kitty CSI-u, SGR-1006 mouse, paste, `SIGWINCH`) |
| `chiz_dashboard` | Responsive nested dashboard with animated 1/8th-block gauges & `?` help modal |
| `chiz_counter` | Elm/MVU counter with keyboard/mouse focus and real off-thread `Async +10` (`eventfd`) |
| `chiz_gallery` | 4-tab interactive widget gallery (`Controls`, `TextInput`, 1k-item `List` & `Table`, `SplitPane`, `Modal`) |

## Benchmarks (`200×60` = 12,000 cells, GCC 15.2 `-O3`)

| Workload | Latency / Throughput |
| :--- | :--- |
| Full-frame redraw + ANSI emit (`DECSET 2026`) | **0.348 ms** (~2,870 FPS) |
| Partial diff (3 rows updated) | **0.376 ms** |
| Identical frame (no-op diff, 0 bytes written) | **0.359 ms** |
| 100,000-item virtualized `List` render + diff | **0.245 ms** (~4,080 FPS) |
| `VtParser` (2 MiB mixed CSI / Kitty / SGR / UTF-8 stream) | **66.2 MiB/s** (562k events in 30.2 ms) |

## License

See [LICENSE](LICENSE).
