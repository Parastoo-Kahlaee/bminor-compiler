#include "bminor/source.hpp"

#include <iomanip>
#include <sstream>

namespace bminor {

std::string quoted(std::string_view text) {
    std::ostringstream out;
    out << '"';
    for (unsigned char c : text) {
        switch (c) {
        case '\n': out << "\\n"; break;
        case '\r': out << "\\r"; break;
        case '\t': out << "\\t"; break;
        case '\\': out << "\\\\"; break;
        case '"': out << "\\\""; break;
        default:
            if (c < 32 || c >= 127) {
                out << "\\x" << std::hex << std::setw(2)
                    << std::setfill('0') << static_cast<unsigned>(c) << std::dec;
            } else {
                out << static_cast<char>(c);
            }
        }
    }
    return out.str() + '"';
}

std::string describe(const Diagnostic& diagnostic) {
    const auto& at = diagnostic.span.begin;
    return at.file + ':' + std::to_string(at.line) + ':' +
           std::to_string(at.column) + ": " + diagnostic.stage +
           " error: " + diagnostic.message;
}

} // namespace bminor
