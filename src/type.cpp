#include "bminor/type.hpp"

#include <utility>

namespace bminor {

TypePtr make_scalar(TypeKind kind) {
    return std::make_shared<const Type>(Type{kind, nullptr, {}, std::nullopt});
}

TypePtr make_array(TypePtr element, std::optional<std::int64_t> size) {
    return std::make_shared<const Type>(Type{TypeKind::Array, std::move(element), {}, size});
}

TypePtr make_function(TypePtr result, std::vector<TypePtr> parameters) {
    return std::make_shared<const Type>(
        Type{TypeKind::Function, std::move(result), std::move(parameters), std::nullopt});
}

bool is_error(const TypePtr& type) { return !type || type->kind == TypeKind::Error; }

bool contains_error(const TypePtr& type) {
    if (is_error(type)) return true;
    if (type->kind == TypeKind::Array)
        return type->size == Type::invalid_size || contains_error(type->element);
    if (type->kind == TypeKind::Function) {
        if (contains_error(type->element)) return true;
        for (const auto& parameter : type->parameters)
            if (contains_error(parameter)) return true;
    }
    return false;
}

namespace {

bool match(const TypePtr& expected, const TypePtr& actual, bool passing) {
    if (is_error(expected) || is_error(actual)) return true;
    if (expected->kind != actual->kind) return false;
    if (expected->kind == TypeKind::Array) {
        const bool unknown = expected->size == Type::invalid_size || actual->size == Type::invalid_size;
        const bool any_size = passing && !expected->size;
        if (!unknown && !any_size && expected->size != actual->size) return false;
        return match(expected->element, actual->element, passing);
    }
    if (expected->kind == TypeKind::Function) {
        if (expected->parameters.size() != actual->parameters.size()) return false;
        // A function value must have exactly the declared signature.
        for (std::size_t i = 0; i < expected->parameters.size(); ++i)
            if (!match(expected->parameters[i], actual->parameters[i], false)) return false;
        return match(expected->element, actual->element, false);
    }
    return true;
}

} // namespace

bool same_type(const TypePtr& left, const TypePtr& right) { return match(left, right, false); }

bool accepts(const TypePtr& parameter, const TypePtr& argument) {
    return match(parameter, argument, true);
}

std::string to_string(const TypePtr& type) {
    if (is_error(type)) return "<error>";
    switch (type->kind) {
    case TypeKind::Integer: return "integer";
    case TypeKind::Boolean: return "boolean";
    case TypeKind::Char: return "char";
    case TypeKind::String: return "string";
    case TypeKind::Void: return "void";
    case TypeKind::Array: {
        std::string size;
        if (type->size) size = *type->size == Type::invalid_size ? "?" : std::to_string(*type->size);
        return "array [" + size + "] " + to_string(type->element);
    }
    case TypeKind::Function: {
        std::string text = "function " + to_string(type->element) + " (";
        for (std::size_t i = 0; i < type->parameters.size(); ++i) {
            if (i) text += ", ";
            text += to_string(type->parameters[i]);
        }
        return text + ")";
    }
    case TypeKind::Error: break;
    }
    return "<error>";
}

} // namespace bminor
