#pragma once

#include "bminor/resolver.hpp"

#include <algorithm>

namespace bminor {

enum class SemanticCode {
    TypeMismatch, InvalidOperand, NotAssignable, NotCallable, ArgumentCount, ArgumentType,
    InvalidIndex, ReturnType, NonBooleanCondition, InvalidInitializer, NonConstantInitializer,
    InvalidArraySize, InvalidElementType, SignatureMismatch, IntegerOverflow, InvalidPrint,
    MainSignature, UseBeforeInitialization
};

// Same fields as ResolutionDiagnostic, so one serializer can handle both.
struct SemanticDiagnostic {
    Span span;
    ResolutionSeverity severity;
    SemanticCode code;
    std::string message;
    std::optional<Span> related_span;
};

std::string_view semantic_code_name(SemanticCode code);
bool has_errors(const std::vector<SemanticDiagnostic>& diagnostics);
// Stable ordering by source position.
void sort_diagnostics(std::vector<SemanticDiagnostic>& diagnostics);

} // namespace bminor
