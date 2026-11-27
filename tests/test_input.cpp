#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "ansi/input.hpp"

using namespace ansi;

TEST_CASE("InputDecoder decodes plain text as Unicode keys", "[input]") {
    InputDecoder decoder;
    const auto events = decoder.feed("abc");

    REQUIRE(events.size() == 3);

    for (std::size_t i = 0; i < events.size(); ++i) {
        const auto& key = std::get<Key>(events[i]);

        REQUIRE(key.kind == KeyKind::Unicode);
        REQUIRE(key.code == static_cast<std::uint32_t>('a' + i));
        REQUIRE(key.modifiers == KeyModifier::None);
        REQUIRE(key.text == std::string(1, static_cast<char>('a' + i)));
    }
}

TEST_CASE("InputDecoder decodes UTF-8 text", "[input]") {
    InputDecoder decoder;
    const auto events = decoder.feed("\xC3\xA9");

    REQUIRE(events.size() == 1);

    const auto& key = std::get<Key>(events[0]);
    REQUIRE(key.kind == KeyKind::Unicode);
    REQUIRE(key.code == 0xE9);
    REQUIRE(key.text == "\xC3\xA9");
}

TEST_CASE("InputDecoder decodes legacy arrow keys", "[input]") {
    InputDecoder decoder;

    REQUIRE(std::get<Key>(decoder.feed("\x1b[A")[0]).kind == KeyKind::Up);
    REQUIRE(std::get<Key>(decoder.feed("\x1b[B")[0]).kind == KeyKind::Down);
    REQUIRE(std::get<Key>(decoder.feed("\x1b[C")[0]).kind == KeyKind::Right);
    REQUIRE(std::get<Key>(decoder.feed("\x1b[D")[0]).kind == KeyKind::Left);
    REQUIRE(std::get<Key>(decoder.feed("\x1b[H")[0]).kind == KeyKind::Home);
    REQUIRE(std::get<Key>(decoder.feed("\x1b[F")[0]).kind == KeyKind::End);
}

TEST_CASE("InputDecoder decodes Alt as an ESC prefix", "[input]") {
    InputDecoder decoder;
    const auto events = decoder.feed(
        "\x1b"
        "a");

    REQUIRE(events.size() == 1);

    const auto& key = std::get<Key>(events[0]);
    REQUIRE(key.kind == KeyKind::Unicode);
    REQUIRE(key.code == 'a');
    REQUIRE(key.modifiers == KeyModifier::Alt);
    REQUIRE(key.text == "a");
}

TEST_CASE("InputDecoder decodes legacy modifiers", "[input]") {
    InputDecoder decoder;

    const auto shift = std::get<Key>(decoder.feed("\x1b[1;2A")[0]);
    REQUIRE(shift.kind == KeyKind::Up);
    REQUIRE(shift.modifiers == KeyModifier::Shift);

    const auto ctrl = std::get<Key>(decoder.feed("\x1b[1;5A")[0]);
    REQUIRE(ctrl.modifiers == KeyModifier::Ctrl);

    const auto meta = std::get<Key>(decoder.feed("\x1b[1;9A")[0]);
    REQUIRE(meta.modifiers == KeyModifier::Meta);
}

TEST_CASE("InputDecoder decodes control bytes", "[input]") {
    InputDecoder decoder;

    REQUIRE(std::get<Key>(decoder.feed("\r")[0]).kind == KeyKind::Enter);
    REQUIRE(std::get<Key>(decoder.feed("\n")[0]).kind == KeyKind::Enter);
    REQUIRE(std::get<Key>(decoder.feed("\t")[0]).kind == KeyKind::Tab);
    REQUIRE(std::get<Key>(decoder.feed("\x7F")[0]).kind == KeyKind::Backspace);

    const auto ctrl_c = std::get<Key>(decoder.feed("\x03")[0]);
    REQUIRE(ctrl_c.kind == KeyKind::Unicode);
    REQUIRE(ctrl_c.code == 'c');
    REQUIRE(ctrl_c.modifiers == KeyModifier::Ctrl);

    const auto ctrl_space =
        std::get<Key>(decoder.feed(std::string_view{"\x00", 1})[0]);
    REQUIRE(ctrl_space.code == ' ');
    REQUIRE(ctrl_space.modifiers == KeyModifier::Ctrl);

    const auto ctrl_backslash = std::get<Key>(decoder.feed("\x1C")[0]);
    REQUIRE(ctrl_backslash.code == '\\');
    REQUIRE(ctrl_backslash.modifiers == KeyModifier::Ctrl);
}

TEST_CASE("InputDecoder decodes kitty keyboard keys", "[input]") {
    InputDecoder decoder;

    const auto plain = std::get<Key>(decoder.feed("\x1b[97u")[0]);
    REQUIRE(plain.code == 97);
    REQUIRE(plain.modifiers == KeyModifier::None);

    const auto ctrl = std::get<Key>(decoder.feed("\x1b[97;5u")[0]);
    REQUIRE(ctrl.code == 97);
    REQUIRE(ctrl.modifiers == KeyModifier::Ctrl);
}

TEST_CASE("InputDecoder decodes SGR mouse presses", "[input]") {
    InputDecoder decoder;
    const auto events = decoder.feed("\x1b[<0;10;20M");

    REQUIRE(events.size() == 1);

    const auto& mouse = std::get<Mouse>(events[0]);
    REQUIRE(mouse.button == MouseButton::Left);
    REQUIRE(mouse.action == MouseAction::Press);
    REQUIRE(mouse.modifiers == MouseModifier::None);
    REQUIRE(mouse.x == 10);
    REQUIRE(mouse.y == 20);
}

TEST_CASE("InputDecoder decodes SGR mouse releases", "[input]") {
    InputDecoder decoder;

    const auto left = std::get<Mouse>(decoder.feed("\x1b[<0;1;2m")[0]);
    REQUIRE(left.button == MouseButton::Left);
    REQUIRE(left.action == MouseAction::Release);

    const auto middle = std::get<Mouse>(decoder.feed("\x1b[<1;1;2M")[0]);
    REQUIRE(middle.button == MouseButton::Middle);
    REQUIRE(middle.action == MouseAction::Press);

    const auto right = std::get<Mouse>(decoder.feed("\x1b[<2;1;2M")[0]);
    REQUIRE(right.button == MouseButton::Right);
    REQUIRE(right.action == MouseAction::Press);
}

TEST_CASE("InputDecoder decodes SGR mouse motion", "[input]") {
    InputDecoder decoder;

    const auto with_button = std::get<Mouse>(decoder.feed("\x1b[<32;5;6M")[0]);
    REQUIRE(with_button.button == MouseButton::Left);
    REQUIRE(with_button.action == MouseAction::Motion);

    const auto no_button = std::get<Mouse>(decoder.feed("\x1b[<35;5;6M")[0]);
    REQUIRE(no_button.button == MouseButton::None);
    REQUIRE(no_button.action == MouseAction::Motion);
}

TEST_CASE("InputDecoder decodes SGR mouse wheels", "[input]") {
    InputDecoder decoder;

    const auto up = std::get<Mouse>(decoder.feed("\x1b[<64;1;2M")[0]);
    REQUIRE(up.button == MouseButton::WheelUp);
    REQUIRE(up.action == MouseAction::Wheel);

    const auto down = std::get<Mouse>(decoder.feed("\x1b[<65;1;2M")[0]);
    REQUIRE(down.button == MouseButton::WheelDown);

    const auto left = std::get<Mouse>(decoder.feed("\x1b[<66;1;2M")[0]);
    REQUIRE(left.button == MouseButton::WheelLeft);

    const auto right = std::get<Mouse>(decoder.feed("\x1b[<67;1;2M")[0]);
    REQUIRE(right.button == MouseButton::WheelRight);
}

TEST_CASE("InputDecoder decodes SGR mouse modifiers", "[input]") {
    InputDecoder decoder;

    const auto shift = std::get<Mouse>(decoder.feed("\x1b[<4;1;1M")[0]);
    REQUIRE(shift.modifiers == MouseModifier::Shift);

    const auto alt = std::get<Mouse>(decoder.feed("\x1b[<8;1;1M")[0]);
    REQUIRE(alt.modifiers == MouseModifier::Alt);

    const auto ctrl = std::get<Mouse>(decoder.feed("\x1b[<16;1;1M")[0]);
    REQUIRE(ctrl.modifiers == MouseModifier::Ctrl);

    const auto all = std::get<Mouse>(decoder.feed("\x1b[<28;1;1M")[0]);
    REQUIRE(has(all.modifiers, MouseModifier::Shift));
    REQUIRE(has(all.modifiers, MouseModifier::Alt));
    REQUIRE(has(all.modifiers, MouseModifier::Ctrl));
}

TEST_CASE("InputDecoder decodes extra mouse buttons", "[input]") {
    InputDecoder decoder;

    REQUIRE(std::get<Mouse>(decoder.feed("\x1b[<128;1;1M")[0]).button ==
            MouseButton::Button8);
    REQUIRE(std::get<Mouse>(decoder.feed("\x1b[<129;1;1M")[0]).button ==
            MouseButton::Button9);
    REQUIRE(std::get<Mouse>(decoder.feed("\x1b[<130;1;1M")[0]).button ==
            MouseButton::Button10);
    REQUIRE(std::get<Mouse>(decoder.feed("\x1b[<131;1;1M")[0]).button ==
            MouseButton::Button11);
}

TEST_CASE("InputDecoder rejects malformed mouse reports", "[input]") {
    InputDecoder decoder;

    REQUIRE(
        std::holds_alternative<UnknownInput>(decoder.feed("\x1b[<0;1M")[0]));
    REQUIRE(
        std::holds_alternative<UnknownInput>(decoder.feed("\x1b[<0;1;2X")[0]));
    REQUIRE(
        std::holds_alternative<UnknownInput>(decoder.feed("\x1b[0;1;2M")[0]));
}

TEST_CASE("InputDecoder decodes bracketed paste", "[input]") {
    InputDecoder decoder;
    const auto events = decoder.feed("\x1b[200~hello\x1b[201~");

    REQUIRE(events.size() == 2);

    const auto& start = std::get<Paste>(events[0]);
    REQUIRE(start.phase == PastePhase::Start);
    REQUIRE(start.text.empty());

    const auto& end = std::get<Paste>(events[1]);
    REQUIRE(end.phase == PastePhase::End);
    REQUIRE(end.text == "hello");
}

TEST_CASE("InputDecoder collects paste text across feeds", "[input]") {
    InputDecoder decoder;

    const auto start = decoder.feed("\x1b[200~hel");
    REQUIRE(start.size() == 1);
    REQUIRE(std::get<Paste>(start[0]).phase == PastePhase::Start);
    REQUIRE(decoder.pasting());

    const auto end = decoder.feed("lo\x1b[201~");
    REQUIRE(end.size() == 1);
    REQUIRE(std::get<Paste>(end[0]).phase == PastePhase::End);
    REQUIRE(std::get<Paste>(end[0]).text == "hello");
    REQUIRE_FALSE(decoder.pasting());
}

TEST_CASE("InputDecoder preserves paste newlines and tabs", "[input]") {
    InputDecoder decoder;
    const auto events = decoder.feed("\x1b[200~a\nb\tc\x1b[201~");

    REQUIRE(events.size() == 2);
    REQUIRE(std::get<Paste>(events[1]).text == "a\nb\tc");
}

TEST_CASE("InputDecoder handles a paste end without a start", "[input]") {
    InputDecoder decoder;
    const auto events = decoder.feed("\x1b[201~");

    REQUIRE(events.size() == 1);
    REQUIRE(std::get<Paste>(events[0]).phase == PastePhase::End);
    REQUIRE(std::get<Paste>(events[0]).text.empty());
}

TEST_CASE("InputDecoder restarts paste on a nested start", "[input]") {
    InputDecoder decoder;
    const auto events = decoder.feed("\x1b[200~a\x1b[200~b\x1b[201~");

    REQUIRE(events.size() == 3);
    REQUIRE(std::get<Paste>(events[0]).phase == PastePhase::Start);
    REQUIRE(std::get<Paste>(events[1]).phase == PastePhase::Start);
    REQUIRE(std::get<Paste>(events[2]).phase == PastePhase::End);
    REQUIRE(std::get<Paste>(events[2]).text == "b");
}

TEST_CASE("InputDecoder decodes focus events", "[input]") {
    InputDecoder decoder;

    const auto in = decoder.feed("\x1b[I");
    REQUIRE(in.size() == 1);
    REQUIRE(std::get<Focus>(in[0]).focused);

    const auto out = decoder.feed("\x1b[O");
    REQUIRE(out.size() == 1);
    REQUIRE_FALSE(std::get<Focus>(out[0]).focused);
}

TEST_CASE("InputDecoder decodes query replies", "[input]") {
    InputDecoder decoder;
    const auto events = decoder.feed("\x1b[?62;22c");

    REQUIRE(events.size() == 1);
    REQUIRE(std::holds_alternative<QueryReply>(events[0]));

    const auto& reply = std::get<QueryReply>(events[0]);
    REQUIRE(std::holds_alternative<Da1Reply>(reply));
    REQUIRE(std::get<Da1Reply>(reply).has(62));
    REQUIRE(std::get<Da1Reply>(reply).has(22));
}

TEST_CASE("InputDecoder reports unknown events", "[input]") {
    InputDecoder decoder;

    const auto events = decoder.feed("\x1b[999z");
    REQUIRE(events.size() == 1);
    REQUIRE(std::holds_alternative<UnknownInput>(events[0]));
    REQUIRE(std::get<UnknownInput>(events[0]).description == "CSI 999z");
}

TEST_CASE("InputDecoder handles events split across feeds", "[input]") {
    InputDecoder decoder;

    REQUIRE(decoder.feed("\x1b[<0;10").empty());

    const auto events = decoder.feed(";20M");
    REQUIRE(events.size() == 1);

    const auto& mouse = std::get<Mouse>(events[0]);
    REQUIRE(mouse.button == MouseButton::Left);
    REQUIRE(mouse.x == 10);
    REQUIRE(mouse.y == 20);
}

TEST_CASE("InputDecoder decodes mixed input in order", "[input]") {
    InputDecoder decoder;
    const auto events = decoder.feed("a\x1b[<0;1;2M\x1b[I");

    REQUIRE(events.size() == 3);
    REQUIRE(std::holds_alternative<Key>(events[0]));
    REQUIRE(std::holds_alternative<Mouse>(events[1]));
    REQUIRE(std::holds_alternative<Focus>(events[2]));
}

TEST_CASE("InputDecoder reports pending bytes", "[input]") {
    InputDecoder decoder;

    REQUIRE_FALSE(decoder.pending());
    REQUIRE(decoder.feed("\x1b").empty());
    REQUIRE(decoder.pending());

    const auto arrow = decoder.feed("[A");
    REQUIRE(arrow.size() == 1);
    REQUIRE(std::get<Key>(arrow[0]).kind == KeyKind::Up);
    REQUIRE_FALSE(decoder.pending());

    REQUIRE(decoder.feed("\xE4").empty());
    REQUIRE(decoder.pending());

    const auto text = decoder.feed("\xB8\xAD");
    REQUIRE(text.size() == 1);
    REQUIRE(std::get<Key>(text[0]).code == 0x4E2D);
    REQUIRE_FALSE(decoder.pending());
}

TEST_CASE("InputDecoder reset clears paste state", "[input]") {
    InputDecoder decoder;

    (void)decoder.feed("\x1b[200~abc");
    REQUIRE(decoder.pasting());

    decoder.reset();
    REQUIRE_FALSE(decoder.pasting());

    const auto events = decoder.feed("\x1b[201~");
    REQUIRE(events.size() == 1);
    REQUIRE(std::get<Paste>(events[0]).text.empty());
}
