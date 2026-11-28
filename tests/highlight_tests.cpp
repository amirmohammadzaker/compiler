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

    std::ostringstream web;
    bminor::render_html(web, lexed, parsed);
    const auto html = web.str();
    assert(html.find("<style>") != std::string::npos);
    assert(html.find("<pre>\n\r\n<span class=\"comment\">// Colors</span>") != std::string::npos);
    const std::string html_function = "<span class=\"function\">show</span>";
    const auto first = html.find(html_function);
    assert(first != std::string::npos);
    assert(html.find(html_function, first + html_function.size()) != std::string::npos);
    assert(html.find("<span class=\"name\">value</span>") != std::string::npos);
    assert(html.find("<span class=\"text\">&quot;&lt;&gt;&amp;&quot;</span>") != std::string::npos);
    assert(html.find("<span class=\"error\">@</span>") != std::string::npos);

    const bminor::Source recovery{
        "recovery.bminor", "x: integer = ; f: function void() = { f(); }"
    };
    const auto recovery_lexed = bminor::lex(recovery);
    const auto recovery_parsed = bminor::parse(recovery_lexed);
    assert(recovery_lexed.diagnostics.empty() && recovery_parsed.diagnostics.size() == 1);
    std::ostringstream recovery_web;
    bminor::render_html(recovery_web, recovery_lexed, recovery_parsed);
    assert(recovery_web.str().find("<span class=\"error\">;</span>") != std::string::npos);
    assert(recovery_web.str().find("<span class=\"function\">f</span>") != std::string::npos);

    const bminor::Source missing_delimiters{
        "missing-delimiters.bminor",
        "first: function void() = {\n print 1\n second();\n"
        "second: function void() = { return; }\n"
    };
    const auto missing_lexed = bminor::lex(missing_delimiters);
    const auto missing_parsed = bminor::parse(missing_lexed);
    assert(missing_parsed.diagnostics.size() == 2);
    std::ostringstream missing_web;
    bminor::render_html(missing_web, missing_lexed, missing_parsed);
    const auto highlighted = missing_web.str();
    const std::string second_function = "<span class=\"function\">second</span>";
    const auto second_call = highlighted.find(second_function + "()");
    assert(second_call != std::string::npos);
    assert(highlighted.find(second_function + ":", second_call) != std::string::npos);

    const bminor::Source brace_before_else{
        "brace-before-else.bminor",
        "first: function void() = { if (true) { print 1;\nelse { second(); } }\n"
        "second: function void() = { return; }\n"
    };
    const auto else_lexed = bminor::lex(brace_before_else);
    const auto else_parsed = bminor::parse(else_lexed);
    assert(else_parsed.diagnostics.size() == 1);
    std::ostringstream else_web;
    bminor::render_html(else_web, else_lexed, else_parsed);
    assert(else_web.str().find("<span class=\"kw\">else</span>") != std::string::npos);
}
