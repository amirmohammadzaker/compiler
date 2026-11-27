#include "highlight.hpp"

#include <cassert>
#include <sstream>

namespace {

std::string without_ansi(std::string_view text) {
    std::string plain;
    for (std::size_t index = 0; index < text.size(); ++index) {
        if (text[index] == '\x1b') {
            index = text.find('m', index);
            assert(index != std::string_view::npos);
        } else {
            plain += text[index];
        }
    }
    return plain;
}

} // namespace

int main() {
    const bminor::Source source{
        "highlight.bminor",
        "\r\n// Colors\r\n"
        "show: function void() = {\r\n"
        "    value: integer = 2;\r\n"
        "    print value, \"<>&\";\r\n"
        "    (show)();\r\n"
        "    @;\r\n"
        "}\r\n"
    };
    const auto lexed = bminor::lex(source);
    const auto parsed = bminor::parse(lexed);
    assert(lexed.diagnostics.size() == 1 && parsed.diagnostics.empty());

    std::ostringstream output;
    bminor::render_ansi(output, lexed, parsed);
    const auto ansi = output.str();
    assert(without_ansi(ansi) == source.text);
    const std::string function = "\x1b[33mshow\x1b[0m";
    assert(ansi.find(function) == source.text.find("show") + std::string("\x1b[2;3;90m\x1b[0m").size());
    assert(ansi.find(function, ansi.find(function) + function.size()) != std::string::npos);
    assert(ansi.find("value:") != std::string::npos);
    assert(ansi.find("\x1b[4;31m@\x1b[0m") != std::string::npos);
}
