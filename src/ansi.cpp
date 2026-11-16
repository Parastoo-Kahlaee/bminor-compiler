#include "bminor/render.hpp"

#include <stdexcept>

namespace bminor {

void render_ansi(const std::vector<Token>& tokens, const std::vector<Style>& styles,
                 std::ostream& out) {
    if (tokens.size() != styles.size()) throw std::invalid_argument("token/style count mismatch");
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        if (tokens[i].kind == TokenKind::End) continue;
        const auto& style = style_info(styles[i]);
        out << "\x1b[0";
        if (style.bold) out << ";1";
        if (style.italic) out << ";3";
        if (style.underline) out << ";4";
        out << ";38;2;" << style.red << ';' << style.green << ';' << style.blue
            << ";48;2;30;30;30m" << tokens[i].lexeme;
    }
    out << "\x1b[0m";
}

} // namespace bminor
