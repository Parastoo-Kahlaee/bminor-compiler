#include "bminor/semantic_diagnostic.hpp"

namespace bminor {

std::string_view semantic_code_name(SemanticCode code) {
    switch (code) {
    case SemanticCode::TypeMismatch: return "type-mismatch";
    case SemanticCode::InvalidOperand: return "invalid-operand";
    case SemanticCode::NotAssignable: return "not-assignable";
    case SemanticCode::NotCallable: return "not-callable";
    case SemanticCode::ArgumentCount: return "argument-count";
    case SemanticCode::ArgumentType: return "argument-type";
    case SemanticCode::InvalidIndex: return "invalid-index";
    case SemanticCode::ReturnType: return "return-type";
    case SemanticCode::NonBooleanCondition: return "non-boolean-condition";
    case SemanticCode::InvalidInitializer: return "invalid-initializer";
    case SemanticCode::NonConstantInitializer: return "non-constant-initializer";
    case SemanticCode::InvalidArraySize: return "invalid-array-size";
    case SemanticCode::InvalidElementType: return "invalid-element-type";
    case SemanticCode::SignatureMismatch: return "signature-mismatch";
    case SemanticCode::IntegerOverflow: return "integer-overflow";
    case SemanticCode::InvalidPrint: return "invalid-print";
    case SemanticCode::MainSignature: return "main-signature";
    case SemanticCode::UseBeforeInitialization: return "use-before-initialization";
    }
    return "unknown";
}

bool has_errors(const std::vector<SemanticDiagnostic>& diagnostics) {
    return std::any_of(diagnostics.begin(), diagnostics.end(), [](const auto& diagnostic) {
        return diagnostic.severity == ResolutionSeverity::Error;
    });
}

void sort_diagnostics(std::vector<SemanticDiagnostic>& diagnostics) {
    std::stable_sort(diagnostics.begin(), diagnostics.end(), [](const auto& a, const auto& b) {
        return a.span.begin.offset < b.span.begin.offset;
    });
}

} // namespace bminor
