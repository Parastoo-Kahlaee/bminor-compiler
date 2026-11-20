#include "bminor/render.hpp"

#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace bminor {
namespace {

std::string escape_html(std::string_view text) {
    std::string escaped;
    for (char c : text) {
        switch (c) {
        case '&': escaped += "&amp;"; break;
        case '<': escaped += "&lt;"; break;
        case '>': escaped += "&gt;"; break;
        case '"': escaped += "&quot;"; break;
        case '\'': escaped += "&#39;"; break;
        case '\r': escaped += "&#13;"; break;
        case '\0': escaped += "&#x2400;"; break;
        default: escaped += c;
        }
    }
    return escaped;
}

std::string color(const StyleInfo& style) {
    std::ostringstream out;
    out << '#' << std::hex << std::setfill('0') << std::setw(2) << style.red
        << std::setw(2) << style.green << std::setw(2) << style.blue;
    return out.str();
}

} // namespace

void render_html(const SourceFile& source, const std::vector<Token>& tokens,
                 const std::vector<Style>& styles, std::ostream& out) {
    if (tokens.size() != styles.size()) throw std::invalid_argument("token/style count mismatch");
    out << "<!doctype html>\n<html lang=\"en\">\n<head>\n<meta charset=\"utf-8\">\n"
        << "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n"
        << "<title>" << escape_html(source.name) << " - B-Minor</title>\n<style>\n"
        << "body { margin: 0; padding: 24px; background: #1e1e1e; color: #f4f4f4; }\n"
        << ".source { margin: 0; overflow-x: auto; tab-size: 4; line-height: 1.6; "
        << "font: 15px/1.6 Consolas, monospace; white-space: pre; }\n"
        << "code { font: inherit; }\n";
    for (std::size_t i = 0; i <= static_cast<std::size_t>(Style::Error); ++i) {
        const auto& style = style_info(static_cast<Style>(i));
        out << '.' << style.css_class << " { color: " << color(style) << ';';
        if (style.bold) out << " font-weight: bold;";
        if (style.italic) out << " font-style: italic;";
        if (style.underline) out << " text-decoration: underline;";
        out << " }\n";
    }
    out << "</style>\n</head>\n<body>\n<pre class=\"source\"><code>";
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        if (tokens[i].kind == TokenKind::End) continue;
        const bool styled = styles[i] != Style::Default;
        if (styled) out << "<span class=\"" << style_info(styles[i]).css_class << "\">";
        out << escape_html(tokens[i].lexeme);
        if (styled) out << "</span>";
    }
    out << "</code></pre>\n</body>\n</html>\n";
}

} // namespace bminor
