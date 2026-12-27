#pragma once

#include "bminor/ast.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace bminor {

// Error is the "unknown" type: it is compatible with everything so that one
// mistake is reported once and does not cascade.
enum class TypeKind { Integer, Boolean, Char, String, Void, Array, Function, Error };

struct Type;
using TypePtr = std::shared_ptr<const Type>;

// Immutable structural type. Parameter names are never part of a type.
struct Type {
    static constexpr std::int64_t invalid_size = -1;

    TypeKind kind = TypeKind::Error;
    TypePtr element;                    // Array element or function result.
    std::vector<TypePtr> parameters;    // Function parameters, in order.
    std::optional<std::int64_t> size;   // Array only; empty for array [].
};

TypePtr make_scalar(TypeKind kind);
TypePtr make_array(TypePtr element, std::optional<std::int64_t> size);
TypePtr make_function(TypePtr result, std::vector<TypePtr> parameters);

bool is_error(const TypePtr& type);        // The type itself is unknown.
bool contains_error(const TypePtr& type);  // Any component is unknown.
// Exact structural equality, including array sizes.
bool same_type(const TypePtr& left, const TypePtr& right);
// Argument passing: same_type, except that array [] accepts any array size.
bool accepts(const TypePtr& parameter, const TypePtr& argument);
std::string to_string(const TypePtr& type);

} // namespace bminor
