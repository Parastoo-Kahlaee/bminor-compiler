#pragma once

#include "bminor/editor.hpp"

namespace bminor {
struct EditorDiagnostic {
    Span span;
    ResolutionSeverity severity;
    std::string stage;
    std::string code;
    std::string message;
    std::optional<Span> related_span;
};
std::vector<EditorDiagnostic> editor_diagnostics(
    const std::vector<Diagnostic>& syntax, const ResolutionResult& resolution,
    const TypeCheckResult& types, const std::vector<SemanticDiagnostic>& flow);
bool editor_has_errors(const std::vector<EditorDiagnostic>& diagnostics);
std::string json_string(std::string_view value);
std::string diagnostics_json(const std::vector<EditorDiagnostic>& diagnostics);
std::string completion_json(const CompletionResult& result);
std::string hover_json(const std::optional<Hover>& result);
} // namespace bminor
