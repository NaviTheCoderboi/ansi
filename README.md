# ansi

A small header-only C++23 library for working with ANSI escape sequences. It writes terminal sequences, parses them back, and handles the annoying parts: text width, grapheme clusters, truncating and wrapping styled text, keyboard input, and mouse input.

Everything lives in `include/ansi`. Drop that folder on your include path and you're done. No compiled library, no dependencies.

## Installation

The library is header-only, so there is nothing to compile or link. You need a C++23 compiler and the `include/ansi` directory on your include path.

### CMake projects

Use `FetchContent` to fetch the library directly from GitHub:

```cmake
include(FetchContent)

FetchContent_Declare(
    ansi
    GIT_REPOSITORY https://github.com/NaviTheCoderboi/ansi.git
    GIT_TAG main
)
FetchContent_MakeAvailable(ansi)

target_link_libraries(my_app PRIVATE ansi::ansi)
```

Or vendor a copy of the repository and use `add_subdirectory`:

```cmake
add_subdirectory(path/to/ansi)

target_link_libraries(my_app PRIVATE ansi::ansi)
```

Linking `ansi::ansi` adds the include directory and the C++23 requirement automatically.

To install the headers system-wide (or into a local prefix) and use the package from another CMake project:

```sh
cmake -S . -B build
cmake --build build
cmake --install build --prefix /usr/local
```

Use `--prefix "$HOME/.local"` if you do not want to install system-wide. Then in your project:

```cmake
find_package(ansi 0.1 CONFIG REQUIRED)

target_link_libraries(my_app PRIVATE ansi::ansi)
```

For a non-standard install prefix, point CMake at it when configuring your project:

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH="$HOME/.local"
```

### Non-CMake projects

Copy `include/ansi` into your project, or install the headers with the command above, and add the include directory to your compiler flags. For example:

```sh
# space after -I is optional
c++ -std=c++23 -I/path/to/ansi/include main.cpp -o app
```

If you installed to `/usr/local`, use `-I/usr/local/include`; for a local prefix, use `-I"$HOME/.local/include"`. There is no library to link.

The `data/` directory is only used by the tests and by the script that regenerates the Unicode tables. It is not needed at runtime.

## Building and testing

By default only the demo target is built. Tests are optional and enabled with `ANSI_BUILD_TESTS`:

```sh
cmake -S . -B build -DANSI_BUILD_TESTS=ON
cmake --build build
ctest --test-dir build
```

Catch2 is only required when `ANSI_BUILD_TESTS=ON`. The demo target `ansi_demo` builds from `src/main.cpp` and currently does nothing.

## Quick start

```cpp
#include <ansi/ansi.hpp>
#include <unistd.h>

int main() {
    ansi::FdSink out(STDOUT_FILENO);

    ansi::sgr(out, ansi::Style{
        .attrs = ansi::Attr::Bold,
        .fg = ansi::colors::green,
    });

    out.write("hello\n");

    ansi::sgr(out, {});   // reset
    out.flush();
}
```

`FdSink` buffers writes and flushes when destroyed. Call `flush()` yourself if you need output now. `flush()` returns `false` on error, and `error()` gives the errno value.

If you only want a string, use `ansi::StringSink` and read its `buf` member.

## How sinks work

Most functions are templates over `ansi::Sink`:

```cpp
template <class S>
concept Sink = requires(S& s, std::string_view sv) {
    { s.write(sv) } -> std::same_as<void>;
};
```

Any type with a `write(std::string_view)` method works. The two built in sinks are:

- `StringSink`: appends to a `std::string` named `buf`.
- `FdSink`: writes to a file descriptor through an 8 KiB buffer.

## Styles and colors

```cpp
ansi::Style style;
style.attrs = ansi::Attr::Bold | ansi::Attr::Italic;
style.underline = ansi::UnderlineStyle::Curly;
style.fg = ansi::colors::bright_cyan;
style.bg = ansi::Color::rgb(30, 30, 30);
style.underline_color = ansi::Color::indexed(208);

ansi::sgr(out, style);
ansi::sgr_diff(out, old_style, new_style);  // writes only the changes
```

`Attr` is a bit flag enum: `Bold`, `Faint`, `Italic`, `Blink`, `Reverse`, `Conceal`, `Strike`. Use `ansi::has(style.attrs, ansi::Attr::Bold)` to test one.

`UnderlineStyle` can be `None`, `Single`, `Double`, `Curly`, `Dotted`, or `Dashed`.

`Color` has three kinds:

- `Color::default_color()`
- `Color::basic_color(BasicColor::Red)`
- `Color::indexed(196)`
- `Color::rgb(255, 100, 0)`

The `ansi::colors` namespace has constants for all 16 basic colors: `black`, `red`, ..., `bright_white`.

`sgr_diff` compares two styles and picks whichever is shorter: the difference sequence or a full reset plus style.

## Cursor and screen

```cpp
ansi::cursor_up(out, 2);
ansi::cursor_down(out);
ansi::cursor_to(out, row, col);   // zero-based
ansi::cursor_column(out, col);    // zero-based
ansi::cursor_home(out);

ansi::erase_display(out, ansi::EraseMode::All);
ansi::erase_line(out, ansi::EraseMode::ToEnd);
ansi::erase_scrollback(out);
```

`EraseMode` is `ToEnd`, `ToStart`, or `All`. Moving by zero does nothing.

## Terminal modes

```cpp
ansi::alt_screen(out, true);
ansi::cursor_visible(out, false);
ansi::bracketed_paste(out, true);
ansi::focus_events(out, true);
ansi::synchronized_output(out, true);
ansi::grapheme_clustering(out, true);
ansi::application_cursor_keys(out, true);
ansi::line_wrap(out, false);
ansi::mouse_sgr(out, true);
ansi::mouse_utf8(out, true);
ansi::application_keypad(out, true);

ansi::mouse(out, ansi::MouseMode::Drag);
```

`MouseMode` is `Off`, `Click`, `Drag`, or `Motion`.

For cleanup, `ModeGuard` tracks the modes you set and writes the opposite state when it is destroyed. You can also call `restore()` yourself:

```cpp
{
    ansi::ModeGuard guard(out);
    guard.alt_screen(true);
    guard.cursor_visible(false);
    guard.mouse(ansi::MouseMode::Drag);
}   // restored here
```

## Titles, links, clipboard

```cpp
ansi::set_title(out, "my app");
ansi::set_icon_name(out, "app");
ansi::set_title_and_icon(out, "my app");

if (ansi::hyperlink(out, "https://example.com", "id=1"))
    out.write("click me");
ansi::hyperlink_close(out);

ansi::clipboard_copy(out, "copied text", 'c');
ansi::clipboard_query(out, 'c');
```

The OSC functions sanitize control characters in titles. `hyperlink` returns `false` for an empty URI, control characters, or a semicolon in the params. `clipboard_copy` and `clipboard_query` return `false` for an invalid selection character.

All of these accept a terminator as the last argument: `OscTerminator::St` (default) or `OscTerminator::Bel`.

## Kitty keyboard protocol

```cpp
ansi::enable_keyboard(out);          // all flags
ansi::set_keyboard_flags(out, ansi::KeyboardFlags::Disambiguate |
                                  ansi::KeyboardFlags::EventTypes);
ansi::push_keyboard_flags(out);
ansi::pop_keyboard_flags(out);
ansi::disable_keyboard(out);
```

`KeyboardFlags` has `Disambiguate`, `EventTypes`, `AlternateKeys`, `AllKeys`, and `AssociatedText`. `KeyboardGuard` pushes flags on construction and pops them on destruction.

## Parsing escape sequences

The parser is a state machine. Give it a handler that accepts `const ansi::Event&`.

```cpp
struct Handler {
    void operator()(const ansi::Event& event) {
        std::visit([](const auto& e) {
            // Print, Execute, Csi, Esc, Osc, Dcs, or Ss3
        }, event);
    }
};

ansi::Parser<Handler> parser{Handler{}};
parser.feed("hello \x1b[31mred\x1b[0m");
```

`Event` is a `std::variant` of:

- `Print`: UTF-8 text you can display.
- `Execute`: a C0 control byte.
- `Csi`: parameters, intermediates, private marker, final byte.
- `Esc`: intermediates and final byte.
- `Osc`: payload string.
- `Dcs`: parameters, intermediates, marker, final, and payload.
- `Ss3`: final byte.

The parser keeps partial sequences between `feed` calls, so you can feed a socket or terminal byte stream in chunks. It emits `U+FFFD` for invalid UTF-8. `pending()` tells you if it is in the middle of a sequence. `reset()` clears state.

Event string views point into the input you passed or into the parser's own buffers. Copy the data if you need it after the handler returns or before the next `feed`.

Limits: 16 CSI parameters, 2 intermediate bytes, 4096 bytes for OSC and DCS. Those defaults are template parameters on `Parser`. `InputParser` is the same parser but also emits DEL (`0x7F`) as `Execute`.

`ansi::describe(event)` turns an event into a readable string. It is meant for debugging and tests.

## Tracking the current style

`Tracker` follows SGR and hyperlink sequences and keeps the state up to date.

```cpp
ansi::Tracker tracker;
tracker.apply(event);

ansi::Style current = tracker.style();
bool link = tracker.link_open();
std::string_view uri = tracker.link();
```

It understands common SGR attributes, underline styles, basic/indexed/RGB colors, and OSC 8 links.

## Working with styled text

### strip

Removes escape sequences. Keeps newlines and tabs.

```cpp
std::string plain = ansi::strip("\x1b[31mred\x1b[0m");  // "red"
ansi::strip(out, styled_text);
```

### width

`ansi::width(text)` returns the display width and ignores escape sequences.

```cpp
int w = ansi::width("\x1b[1mhello\x1b[0m");  // 5
```

If the text is already plain, use `ansi::string_width(text)`. For a single code point use `ansi::cp_width(cp)`. For one grapheme cluster use `ansi::grapheme_width(cluster)`.

Wide characters count as 2. Combining marks, zero-width joiners, and control characters count as 0. Pass `WidthOptions{.ambiguous_wide = true}` if you want East Asian ambiguous characters to count as 2.

By default, `grapheme_width` and `string_width` measure whole grapheme clusters. Set `WidthOptions{.grapheme_clustering = false}` to sum the widths of individual code points instead; this is useful for older terminals that do not handle grapheme clustering correctly.

### truncate

```cpp
ansi::truncate(out, text, 20);
ansi::truncate(out, text, 20, "...");
```

It cuts at a grapheme boundary and adds the tail only if something was cut and the tail fits. It closes any open style and hyperlink before returning.

### wrap

```cpp
ansi::wrap(out, text, 40);
```

Breaks between grapheme clusters when the next one would go past the width. It does not split words specially; a long word will break. Active styles are closed before the newline and reopened after it.

### cut

```cpp
ansi::cut(out, text, 5, 25);
```

Keeps columns 5 to 25 (zero-based, end exclusive). If a wide character sits on the edge, the visible part is replaced with spaces so the column count stays correct. Styles and links that overlap the range are carried over.

### graphemes

```cpp
for (std::string_view cluster : ansi::graphemes(text))
    use(cluster);

std::size_t n = ansi::next_grapheme(text);  // byte length of the first cluster
```

The Unicode tables are generated from the files in `data/` by `tools/genUnicodeTables.py`. The current data is Unicode 18.0.0.

## UTF-8 helpers

```cpp
ansi::Utf8Decoded d = ansi::decode(bytes);
if (d.ok()) {
    char32_t cp = d.cp;
    std::size_t len = d.len;
}

ansi::encode(0x1F600, out);
```

`decode` tells you if the sequence is `Ok`, `Invalid`, or `Incomplete`. `encode` writes U+FFFD and returns `false` for invalid code points or surrogates.

## Base64

```cpp
std::string encoded = ansi::base64_encode("hello");
std::optional<std::string> decoded = ansi::base64_decode(encoded);
ansi::base64_encode(out, "hello");
ansi::base64_decode(out, encoded);
```

Decoding returns `std::nullopt` on bad input. It also rejects wrong padding and non-zero unused bits.

## Keyboard and mouse input

`InputDecoder` turns raw terminal bytes into input events.

```cpp
ansi::InputDecoder input;

for (const ansi::InputEvent& event : input.feed(bytes)) {
    std::visit([](const auto& e) {
        // Key, Mouse, Paste, Focus, QueryReply, or UnknownInput
    }, event);
}
```

It handles kitty keyboard keys, legacy CSI keys, SS3 keys, Alt+key, control keys, UTF-8 text, SGR mouse reports, bracketed paste, focus events, and terminal query replies. `feed` returns a vector by value. Call `pending()` to check for an unfinished sequence and `reset()` to start over.

`Key` has `kind`, `code`, `shifted_code`, `base_layout_code`, `modifiers`, `event`, and `text`. `KeyKind` covers Unicode, arrows, function keys, keypad keys, media keys, and modifiers. `KeyModifier` is a bit flag: Shift, Alt, Ctrl, Super, Hyper, Meta, CapsLock, NumLock.

`KeyDecoder` is available on its own if you already parse events and just want keys:

```cpp
ansi::KeyDecoder decoder;
if (auto key = decoder.feed(event))
    use(*key);
```

## Terminal queries

```cpp
ansi::query_da1(out);
ansi::query_da2(out);
ansi::query_xtversion(out);
ansi::query_decrqm(out, 2026);
ansi::query_kitty_keyboard(out);
ansi::query_features(out);   // sends several queries plus a DA1 barrier
```

Replies come back through the parser as events. `decode_query_reply(event)` returns a `QueryReply` or `std::nullopt`. `QueryCollector` is a handler that collects replies for you:

```cpp
ansi::QueryCollector collector;
ansi::Parser<ansi::QueryCollector&> parser{collector};
parser.feed(input);

if (collector.complete()) {
    auto version = collector.xtversion();
    auto keyboard = collector.kitty_keyboard();
    auto modes = collector.decrqm();
}
```

`complete()` becomes true when the DA1 barrier arrives, which is why `query_features` sends DA1 last.

## Low-level CSI

If the helpers do not cover a sequence you need, `ansi::fmt::csi` writes the raw form:

```cpp
ansi::fmt::csi(out, 'H');
ansi::fmt::csi(out, 5, 'A');
ansi::fmt::csi(out, 10, 20, 'H');
ansi::fmt::write_uint(out, 42);
```

## Things to know

- The library is header-only, but the Unicode tables make `unicode_tables.hpp` fairly large. Include only what you use if compile time matters.
- `Parser` stores fixed buffers for OSC and DCS. If a sequence is longer than the limit it is dropped instead of growing memory.
- Cursor and cut coordinates are zero-based. Mouse coordinates from the terminal are one-based.
- `FdSink` is not thread-safe. One sink per thread, or lock around it.
- This targets Unix-like systems because `FdSink` uses `unistd.h`. The rest is portable.
