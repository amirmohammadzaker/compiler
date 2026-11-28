#ifndef BMINOR_HIGHLIGHT_HPP
#define BMINOR_HIGHLIGHT_HPP

#include "parser.hpp"

#include <iosfwd>

namespace bminor {

void render_ansi(std::ostream& output, const LexResult& lexed, const ParseResult& parsed);
void render_html(std::ostream& output, const LexResult& lexed, const ParseResult& parsed);

} // namespace bminor

#endif
