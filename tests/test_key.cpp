#include <catch2/catch_test_macros.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "ansi/key.hpp"
#include "ansi/parser.hpp"
#include "ansi/utf8.hpp"
#include "text_test_util.hpp"

using namespace ansi;

namespace {

std::optional<Key> decode_one(std::string_view input) {
    KeyDecoder decoder;
    std::optional<Key> result;

    auto handler = [&](const Event& event) {
        if (result) return;

        if (auto key = decoder.feed(event)) result = std::move(key);
    };

    InputParser<decltype(handler)> parser{handler};
    parser.feed(input);

    return result;
}

std::vector<Key> decode_all(std::string_view input) {
    KeyDecoder decoder;
    std::vector<Key> result;

    auto handler = [&](const Event& event) {
        if (auto key = decoder.feed(event)) result.push_back(std::move(*key));
    };

    InputParser<decltype(handler)> parser{handler};
    parser.feed(input);

    return result;
}

}  // namespace

TEST_CASE("Kitty CSI u keys decode modifiers", "[key]") {
    auto key = decode_one("\x1b[97u");
    REQUIRE(key.has_value());
    REQUIRE(key->kind == KeyKind::Unicode);
    REQUIRE(key->code == 97);
    REQUIRE(key->modifiers == KeyModifier::None);
    REQUIRE(key->event == KeyEventType::Press);
    REQUIRE(key->text.empty());

    key = decode_one("\x1b[97;2u");
    REQUIRE(key->modifiers == KeyModifier::Shift);

    key = decode_one("\x1b[97;5u");
    REQUIRE(key->modifiers == KeyModifier::Ctrl);

    key = decode_one("\x1b[97;6u");
    REQUIRE(key->has(KeyModifier::Shift));
    REQUIRE(key->has(KeyModifier::Ctrl));

    key = decode_one("\x1b[97;1u");
    REQUIRE(key->modifiers == KeyModifier::None);
}

TEST_CASE("Kitty CSI u keys decode event types", "[key]") {
    auto key = decode_one("\x1b[97;2:2u");
    REQUIRE(key->modifiers == KeyModifier::Shift);
    REQUIRE(key->event == KeyEventType::Repeat);

    key = decode_one("\x1b[97;2:3u");
    REQUIRE(key->modifiers == KeyModifier::Shift);
    REQUIRE(key->event == KeyEventType::Release);

    key = decode_one("\x1b[97;1:1u");
    REQUIRE(key->modifiers == KeyModifier::None);
    REQUIRE(key->event == KeyEventType::Press);
}

TEST_CASE("Kitty CSI u keys decode alternate keys", "[key]") {
    auto key = decode_one("\x1b[97:65;2;65u");
    REQUIRE(key.has_value());
    REQUIRE(key->code == 97);
    REQUIRE(key->shifted_code == 65);
    REQUIRE(key->base_layout_code == 0);
    REQUIRE(key->modifiers == KeyModifier::Shift);
    REQUIRE(key->text == "A");

    key = decode_one("\x1b[97:65:99;2;97u");
    REQUIRE(key->shifted_code == 65);
    REQUIRE(key->base_layout_code == 99);
    REQUIRE(key->text == "a");

    key = decode_one("\x1b[97::99;2u");
    REQUIRE(key->shifted_code == 0);
    REQUIRE(key->base_layout_code == 99);
    REQUIRE(key->text.empty());
}

TEST_CASE("Kitty CSI u keys decode associated text", "[key]") {
    auto key = decode_one("\x1b[0;;229u");
    REQUIRE(key.has_value());
    REQUIRE(key->kind == KeyKind::Unicode);
    REQUIRE(key->code == 0);
    REQUIRE(key->modifiers == KeyModifier::None);
    REQUIRE(key->text == "\xC3\xA5");

    key = decode_one("\x1b[97;2;97:98u");
    REQUIRE(key.has_value());
    REQUIRE(key->text == "ab");

    key = decode_one("\x1b[97;2;0u");
    REQUIRE(key.has_value());
    REQUIRE(key->text.empty());
}

TEST_CASE("Kitty CSI u functional keys use PUA identities", "[key]") {
    REQUIRE(decode_one("\x1b[27u")->kind == KeyKind::Escape);
    REQUIRE(decode_one("\x1b[13u")->kind == KeyKind::Enter);
    REQUIRE(decode_one("\x1b[9u")->kind == KeyKind::Tab);
    REQUIRE(decode_one("\x1b[127u")->kind == KeyKind::Backspace);

    REQUIRE(decode_one("\x1b[57358u")->kind == KeyKind::CapsLock);
    REQUIRE(decode_one("\x1b[57364u")->kind == KeyKind::F1);
    REQUIRE(decode_one("\x1b[57375u")->kind == KeyKind::F12);
    REQUIRE(decode_one("\x1b[57376u")->kind == KeyKind::F13);
    REQUIRE(decode_one("\x1b[57398u")->kind == KeyKind::F35);
    REQUIRE(decode_one("\x1b[57399u")->kind == KeyKind::Kp0);
    REQUIRE(decode_one("\x1b[57427u")->kind == KeyKind::KpBegin);
    REQUIRE(decode_one("\x1b[57428u")->kind == KeyKind::MediaPlay);
    REQUIRE(decode_one("\x1b[57454u")->kind == KeyKind::IsoLevel5Shift);
}

TEST_CASE("Legacy arrow keys decode", "[key]") {
    REQUIRE(decode_one("\x1b[A")->kind == KeyKind::Up);
    REQUIRE(decode_one("\x1b[B")->kind == KeyKind::Down);
    REQUIRE(decode_one("\x1b[C")->kind == KeyKind::Right);
    REQUIRE(decode_one("\x1b[D")->kind == KeyKind::Left);
    REQUIRE(decode_one("\x1b[H")->kind == KeyKind::Home);
    REQUIRE(decode_one("\x1b[F")->kind == KeyKind::End);

    auto key = decode_one("\x1b[1;2A");
    REQUIRE(key->kind == KeyKind::Up);
    REQUIRE(key->modifiers == KeyModifier::Shift);

    key = decode_one("\x1b[1;5:3A");
    REQUIRE(key->kind == KeyKind::Up);
    REQUIRE(key->modifiers == KeyModifier::Ctrl);
    REQUIRE(key->event == KeyEventType::Release);

    key = decode_one("\x1b[5A");
    REQUIRE(key->kind == KeyKind::Up);
    REQUIRE(key->modifiers == KeyModifier::Ctrl);
}

TEST_CASE("Legacy tilde keys decode", "[key]") {
    REQUIRE(decode_one("\x1b[2~")->kind == KeyKind::Insert);
    REQUIRE(decode_one("\x1b[3~")->kind == KeyKind::Delete);
    REQUIRE(decode_one("\x1b[5~")->kind == KeyKind::PageUp);
    REQUIRE(decode_one("\x1b[6~")->kind == KeyKind::PageDown);
    REQUIRE(decode_one("\x1b[7~")->kind == KeyKind::Home);
    REQUIRE(decode_one("\x1b[8~")->kind == KeyKind::End);
    REQUIRE(decode_one("\x1b[11~")->kind == KeyKind::F1);
    REQUIRE(decode_one("\x1b[15~")->kind == KeyKind::F5);
    REQUIRE(decode_one("\x1b[24~")->kind == KeyKind::F12);
    REQUIRE(decode_one("\x1b[29~")->kind == KeyKind::Menu);

    auto key = decode_one("\x1b[3;5:3~");
    REQUIRE(key->kind == KeyKind::Delete);
    REQUIRE(key->modifiers == KeyModifier::Ctrl);
    REQUIRE(key->event == KeyEventType::Release);

    REQUIRE_FALSE(decode_one("\x1b[99~").has_value());
}

TEST_CASE("SS3 keys decode", "[key]") {
    REQUIRE(decode_one("\x1bOP")->kind == KeyKind::F1);
    REQUIRE(decode_one("\x1bOQ")->kind == KeyKind::F2);
    REQUIRE(decode_one("\x1bOR")->kind == KeyKind::F3);
    REQUIRE(decode_one("\x1bOS")->kind == KeyKind::F4);
    REQUIRE(decode_one("\x1bOA")->kind == KeyKind::Up);
    REQUIRE(decode_one("\x1bOB")->kind == KeyKind::Down);
    REQUIRE(decode_one("\x1bOC")->kind == KeyKind::Right);
    REQUIRE(decode_one("\x1bOD")->kind == KeyKind::Left);
    REQUIRE(decode_one("\x1bOH")->kind == KeyKind::Home);
    REQUIRE(decode_one("\x1bOF")->kind == KeyKind::End);
}

TEST_CASE("Legacy F1-F4 and shift-tab decode", "[key]") {
    auto key = decode_one("\x1b[1;2P");
    REQUIRE(key->kind == KeyKind::F1);
    REQUIRE(key->modifiers == KeyModifier::Shift);

    key = decode_one("\x1b[Z");
    REQUIRE(key->kind == KeyKind::Tab);
    REQUIRE(key->modifiers == KeyModifier::Shift);
}

TEST_CASE("C0 key bytes decode", "[key]") {
    REQUIRE(decode_one("\r")->kind == KeyKind::Enter);
    REQUIRE(decode_one("\n")->kind == KeyKind::Enter);
    REQUIRE(decode_one("\t")->kind == KeyKind::Tab);
    REQUIRE(decode_one("\x7F")->kind == KeyKind::Backspace);
    REQUIRE(decode_one("\x08")->kind == KeyKind::Backspace);
}

TEST_CASE("Query replies are not key events", "[key]") {
    REQUIRE_FALSE(decode_one("\x1b[?5u").has_value());
}

TEST_CASE("Multiple keys decode in order", "[key]") {
    const auto keys = decode_all("\x1b[A\x1b[2~\x1b[97;5u");
    REQUIRE(keys.size() == 3);
    REQUIRE(keys[0].kind == KeyKind::Up);
    REQUIRE(keys[1].kind == KeyKind::Insert);
    REQUIRE(keys[2].kind == KeyKind::Unicode);
    REQUIRE(keys[2].code == 97);
    REQUIRE(keys[2].modifiers == KeyModifier::Ctrl);
}

TEST_CASE("KeyDecoder survives random input", "[key][fuzz]") {
    text_test::Rng rng{0xC0FFEE};

    for (int iteration = 0; iteration < 500; ++iteration) {
        std::string input;
        const int length = rng.range(0, 64);

        for (int i = 0; i < length; ++i) {
            switch (rng.range(0, 6)) {
                case 0:
                    input += '\x1b';
                    break;
                case 1:
                    input += '[';
                    break;
                case 2:
                    input += ';';
                    break;
                case 3:
                    input += ':';
                    break;
                case 4:
                    input += static_cast<char>('0' + rng.range(0, 9));
                    break;
                case 5:
                    input += static_cast<char>(rng.range(0x20, 0x7E));
                    break;
                default:
                    input += static_cast<char>(rng.range(0, 0x7F));
                    break;
            }
        }

        KeyDecoder decoder;
        auto handler = [&](const Event& event) {
            if (const auto key = decoder.feed(event)) {
                std::string_view text = key->text;

                while (!text.empty()) {
                    const Utf8Decoded decoded = decode(text);
                    REQUIRE(decoded.ok());
                    if (decoded.len == 0) break;

                    text.remove_prefix(decoded.len);
                }
            }
        };

        InputParser<decltype(handler)> parser{handler};
        parser.feed(input);
    }
}
