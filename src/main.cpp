#include "ansi/color.hpp"
#include "ansi/cut.hpp"
#include "ansi/sgr.hpp"
#include "ansi/sink.hpp"
#include "ansi/style.hpp"
#include "ansi/text_model.hpp"

int main() {
    ansi::FdSink out(1);

    ansi::StringSink buf;

    ansi::Style hyperlink;
    hyperlink.attrs = ansi::Attr::Bold;
    hyperlink.underline = ansi::UnderlineStyle::Curly;
    hyperlink.fg = ansi::Color::rgb(252, 200, 0);
    hyperlink.underline_color = ansi::Color::rgb(255, 89, 0);

    ansi::sgr(buf, hyperlink);
    buf.write("Click me!");
    ansi::sgr(buf, ansi::Style{});  // reset style

    out.write(buf.buf);
    out.write("\n");

    // cut example
    ansi::StringSink buf2;
    ansi::cut(buf2, buf.buf, 2, 5, ansi::TextModel::Grapheme);

    out.write(buf2.buf);
    out.write("\n");

    out.flush();

    return 0;
}