#include "bminor/editor_output.hpp"

#include <algorithm>
#include <iomanip>
#include <sstream>
#include <tuple>

namespace bminor {
std::string json_string(std::string_view value) {
    std::ostringstream out;
    out << '"';
    for (const unsigned char c : value) {
        if (c == '"') out << "\\\"";
        else if (c == '\\') out << "\\\\";
        else if (c < 0x20) out << "\\u" << std::hex << std::setw(4) << std::setfill('0') << unsigned(c) << std::dec;
        else out << char(c);
    }
    out << '"';
    return out.str();
}
namespace {
void location_json(std::ostream& out, const Location& at) {
    out << "\"file\":" << json_string(at.file) << ",\"line\":" << at.line << ",\"column\":" << at.column;
}
void span_json(std::ostream& out, const Span& span) {
    out << '{';
    location_json(out, span.begin);
    out << ",\"length\":" << (span.end.offset >= span.begin.offset ? span.end.offset - span.begin.offset : 0) << '}';
}
}

std::vector<EditorDiagnostic> editor_diagnostics(
    const std::vector<Diagnostic>& syntax, const ResolutionResult& resolution,
    const TypeCheckResult& types, const std::vector<SemanticDiagnostic>& flow) {
    std::vector<EditorDiagnostic> result;
    for (const auto& d : syntax)
        result.push_back({d.span, ResolutionSeverity::Error, d.stage, d.stage + "-error", d.message, std::nullopt});
    for (const auto& d : resolution.diagnostics)
        result.push_back({d.span, d.severity, "resolver", std::string(resolution_code_name(d.code)), d.message, d.related_span});
    for (const auto& d : types.diagnostics)
        result.push_back({d.span, d.severity, "type", std::string(semantic_code_name(d.code)), d.message, d.related_span});
    for (const auto& d : flow)
        result.push_back({d.span, d.severity, "flow", std::string(semantic_code_name(d.code)), d.message, d.related_span});
    std::stable_sort(result.begin(), result.end(), [](const EditorDiagnostic& a, const EditorDiagnostic& b) {
        return std::tie(a.span.begin.file, a.span.begin.line, a.span.begin.column) <
               std::tie(b.span.begin.file, b.span.begin.line, b.span.begin.column);
    });
    return result;
}
bool editor_has_errors(const std::vector<EditorDiagnostic>& diagnostics) {
    return std::any_of(diagnostics.begin(), diagnostics.end(), [](const EditorDiagnostic& d) {
        return d.severity == ResolutionSeverity::Error;
    });
}
std::string diagnostics_json(const std::vector<EditorDiagnostic>& diagnostics) {
    std::ostringstream out;
    out << '[';
    bool first = true;
    for (const auto& d : diagnostics) {
        if (!first) out << ',';
        first = false;
        out << "{\"severity\":" << json_string(resolution_severity_name(d.severity))
            << ",\"message\":" << json_string(d.message) << ',';
        location_json(out, d.span.begin);
        out << ",\"length\":" << (d.span.end.offset >= d.span.begin.offset ? d.span.end.offset - d.span.begin.offset : 0)
            << ",\"stage\":" << json_string(d.stage) << ",\"code\":" << json_string(d.code);
        if (d.related_span) { out << ",\"related\":"; span_json(out, *d.related_span); }
        out << '}';
    }
    return out.str() + "]\n";
}
std::string completion_json(const CompletionResult& result) {
    std::ostringstream out;
    out << "{\"context\":" << json_string(result.context) << ",\"prefix\":" << json_string(result.prefix)
        << ",\"replacement\":";
    span_json(out, result.replacement);
    out << ",\"expected_type\":" << (result.expected_type ? json_string(to_string(result.expected_type)) : "null")
        << ",\"items\":[";
    bool first = true;
    for (const auto& item : result.items) {
        if (!first) out << ',';
        first = false;
        out << "{\"name\":" << json_string(item.name) << ",\"kind\":" << json_string(item.kind)
            << ",\"type\":" << json_string(item.type) << ",\"symbol_id\":"
            << (item.symbol ? std::to_string(*item.symbol) : "null")
            << ",\"matches_expected\":" << (item.matches_expected ? "true" : "false")
            << ",\"scope_distance\":" << item.scope_distance << '}';
    }
    return out.str() + "]}\n";
}
std::string hover_json(const std::optional<Hover>& result) {
    if (!result) return "null\n";
    std::ostringstream out;
    out << "{\"symbol_id\":" << result->symbol << ",\"name\":" << json_string(result->name)
        << ",\"kind\":" << json_string(result->kind) << ",\"type\":" << json_string(result->type)
        << ",\"signature\":" << (result->signature ? json_string(*result->signature) : "null")
        << ",\"declaration\":{";
    location_json(out, result->declaration);
    return out.str() + "}}\n";
}
} // namespace bminor
