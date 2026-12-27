#pragma once

#include "bminor/semantic_diagnostic.hpp"

namespace bminor {

// Warns for each read of a local scalar variable that is not assigned on every
// path reaching the read. Returns only use-before-initialization warnings.
std::vector<SemanticDiagnostic> check_initialization(const Node& program,
                                                     const ResolutionResult& resolution);

} // namespace bminor
