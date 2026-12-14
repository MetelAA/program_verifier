#include "Z3Translator.hpp"

z3::expr Z3Translator::translate(const FormulaPtr& f) 
{
    if (!f) throw std::runtime_error("Null formula");
    return translate_formula(f);
}

z3::expr Z3Translator::translate_formula(const FormulaPtr& f) 
{
    return std::visit([&](const auto& node) -> z3::expr 
    {
        using T = std::decay_t<decltype(node)>;

        if constexpr (std::is_same_v<T, BooleanLiteral>) 
        {
            return ctx_.bool_val(node.value);
        }
        else if constexpr (std::is_same_v<T, Comparison>) 
        {
            return translate_comparison(node);
        }
        else if constexpr (std::is_same_v<T, Not>) 
        {
            return !translate_formula(node.operand);
        }
        else if constexpr (std::is_same_v<T, And>) 
        {
            return translate_formula(node.left) && translate_formula(node.right);
        }
        else if constexpr (std::is_same_v<T, Or>) 
        {
            return translate_formula(node.left) || translate_formula(node.right);
        }
        else if constexpr (std::is_same_v<T, Implies>) 
        {
            return z3::implies(translate_formula(node.left), translate_formula(node.right));
        }
        else if constexpr (std::is_same_v<T, ForAll>) 
        {
            return translate_forall(node);
        }
        else 
        {
            throw std::runtime_error("Unknown formula node type");
        }
    }, f->node);
}

z3::expr Z3Translator::translate_comparison(const Comparison& c) 
{
    if (!c.left->type || !c.right->type) throw std::runtime_error("Missing type in comparison");
    
    if (c.left->type->kind == TypeKind::Int) 
    {
        z3::expr l = translate_expr_to_int(c.left);
        z3::expr r = translate_expr_to_int(c.right);
        if (c.op == "=") return l == r;
        if (c.op == "!=") return l != r;
        if (c.op == "<") return l < r;
        if (c.op == ">") return l > r;
        if (c.op == "<=") return l <= r;
        if (c.op == ">=") return l >= r;
    } 
    else if (c.left->type->kind == TypeKind::Rat) 
    {
        auto [ln, ld] = translate_expr_to_rat(c.left);
        auto [rn, rd] = translate_expr_to_rat(c.right);
        z3::expr left_val = ln * rd;
        z3::expr right_val = rn * ld;
        if (c.op == "=") return left_val == right_val;
        if (c.op == "!=") return left_val != right_val;
        if (c.op == "<") return left_val < right_val;
        if (c.op == ">") return left_val > right_val;
        if (c.op == "<=") return left_val <= right_val;
        if (c.op == ">=") return left_val >= right_val;
    } 
    else 
    {
        throw std::runtime_error("Poly comparison not supported");
    }
    throw std::runtime_error("Unknown comparison operator: " + c.op);
}

z3::expr Z3Translator::translate_forall(const ForAll& node) 
{
    std::string name = get_var_name(node.variable.symbol);
    std::string fresh = name + "_q" + std::to_string(fresh_counter_++);
    z3::expr var = ctx_.int_const(fresh.c_str());
    
    auto it = overrides_.find(node.variable.symbol);
    bool had_old = (it != overrides_.end());
    z3::expr old_val = had_old ? it->second : ctx_.int_val(0);
    
    overrides_[node.variable.symbol] = var;
    z3::expr body = translate_formula(node.body);
    
    if (had_old) overrides_[node.variable.symbol] = old_val;
    else overrides_.erase(node.variable.symbol);
    
    return z3::forall(var, body);
}

z3::expr Z3Translator::translate_expr_to_int(const ExpressionPtr& e) 
{
    return std::visit([&](const auto& node) -> z3::expr 
    {
        using T = std::decay_t<decltype(node)>;

        if constexpr (std::is_same_v<T, IntegerLiteral>) 
        {
            return ctx_.int_val(node.value.c_str());
        }
        else if constexpr (std::is_same_v<T, VariableReference>) 
        {
            return get_int_var(node.symbol);
        }
        else if constexpr (std::is_same_v<T, ResultReference>) 
        {
            return get_int_var(node.symbol);
        }
        else if constexpr (std::is_same_v<T, UnaryExpression>) 
        {
            z3::expr expr = translate_expr_to_int(node.operand);
            return node.op == "-" ? -expr : expr;
        }
        else if constexpr (std::is_same_v<T, BinaryExpression>) 
        {
            z3::expr l = translate_expr_to_int(node.left);
            z3::expr r = translate_expr_to_int(node.right);
            if (node.op == "+") return l + r;
            if (node.op == "-") return l - r;
            if (node.op == "*") return l * r;
            if (node.op == "div") return l / r; 
            if (node.op == "%") return z3::mod(l, r);
            throw std::runtime_error("Unknown int binary op: " + node.op);
        }
        else if constexpr (std::is_same_v<T, BuiltinCall>) 
        {
            if (node.name == "abs") 
            {
                z3::expr e = translate_expr_to_int(node.arguments[0]);
                return z3::ite(e >= 0, e, -e);
            }
            if (node.name == "num") 
            {
                return translate_expr_to_rat(node.arguments[0]).first;
            }
            if (node.name == "den") 
            {
                return translate_expr_to_rat(node.arguments[0]).second;
            }
            if (node.name == "size") 
            {
                auto type = node.arguments[0]->type;
                if (!type || type->kind != TypeKind::Poly) throw std::runtime_error("size requires poly");
                int n = std::stoi(type->degree);
                return ctx_.int_val(std::to_string(n + 1).c_str());
            }
            throw std::runtime_error("Unknown int builtin: " + node.name);
        }
        else throw std::runtime_error("Expected int expression");
    }, e->node);
}

std::pair<z3::expr, z3::expr> Z3Translator::translate_expr_to_rat(const ExpressionPtr& e) 
{
    return std::visit([&](const auto& node) -> std::pair<z3::expr, z3::expr> 
    {
        using T = std::decay_t<decltype(node)>;

        if constexpr (std::is_same_v<T, VariableReference>) 
        {
            return get_rat_var(node.symbol);
        }
        else if constexpr (std::is_same_v<T, ResultReference>) 
        {
            return get_rat_var(node.symbol);
        }
        else if constexpr (std::is_same_v<T, RatConstructor>) 
        {
            z3::expr n = translate_expr_to_int(node.numerator);
            z3::expr d = translate_expr_to_int(node.denominator);
            return make_rat(n, d);
        }
        else if constexpr (std::is_same_v<T, UnaryExpression>) 
        {
            auto [n, d] = translate_expr_to_rat(node.operand);
            return node.op == "-" ? std::make_pair(-n, d) : std::make_pair(n, d);
        }
        else if constexpr (std::is_same_v<T, BinaryExpression>) 
        {
            auto [ln, ld] = translate_expr_to_rat(node.left);
            auto [rn, rd] = translate_expr_to_rat(node.right);
            if (node.op == "+") return make_rat(ln * rd + rn * ld, ld * rd);
            if (node.op == "-") return make_rat(ln * rd - rn * ld, ld * rd);
            if (node.op == "*") return make_rat(ln * rn, ld * rd);
            if (node.op == "/") return make_rat(ln * rd, ld * rn);
            throw std::runtime_error("Unknown rat binary op: " + node.op);
        }
        else if constexpr (std::is_same_v<T, BuiltinCall>) 
        {
            if (node.name == "coeff") {
                auto [pn, pd] = translate_expr_to_poly(node.arguments[0]);
                z3::expr k = translate_expr_to_int(node.arguments[1]);
                return { z3::select(pn, k), z3::select(pd, k) };
            }
            throw std::runtime_error("Unknown rat builtin: " + node.name);
        }
        else throw std::runtime_error("Expected rat expression");
    }, e->node);
}

std::pair<z3::expr, z3::expr> Z3Translator::translate_expr_to_poly(const ExpressionPtr& e) 
{
    return std::visit([&](const auto& node) -> std::pair<z3::expr, z3::expr> 
    {
        using T = std::decay_t<decltype(node)>;

        if constexpr (std::is_same_v<T, VariableReference>) 
        {
            return get_poly_var(node.symbol);
        }
        else if constexpr (std::is_same_v<T, ResultReference>) 
        {
            return get_poly_var(node.symbol);
        }
        else if constexpr (std::is_same_v<T, BuiltinCall>) 
        {
            if (node.name == "zero_poly") 
            {
                return { z3::const_array(ctx_.int_sort(), ctx_.int_val(0)),
                         z3::const_array(ctx_.int_sort(), ctx_.int_val(1)) };
            }
            if (node.name == "set_coeff") 
            {
                auto [pn, pd] = translate_expr_to_poly(node.arguments[0]);
                z3::expr k = translate_expr_to_int(node.arguments[1]);
                auto [cn, cd] = translate_expr_to_rat(node.arguments[2]);
                return { z3::store(pn, k, cn), z3::store(pd, k, cd) };
            }
            throw std::runtime_error("Unknown poly builtin: " + node.name);
        }
        else throw std::runtime_error("Expected poly expression");
    }, e->node);
}

std::string Z3Translator::get_var_name(SymbolId id) const 
{
    auto it = symbols_.find(id);
    if (it == symbols_.end()) throw std::runtime_error("Unknown symbol id: " + std::to_string(id));
    return it->second.first;
}

z3::expr Z3Translator::get_int_var(SymbolId id) 
{
    auto it = overrides_.find(id);
    if (it != overrides_.end()) return it->second;
    std::string name = get_var_name(id);
    return ctx_.int_const(name.c_str());
}

std::pair<z3::expr, z3::expr> Z3Translator::get_rat_var(SymbolId id) 
{
    std::string name = get_var_name(id);
    return { ctx_.int_const((name + "_num").c_str()),
             ctx_.int_const((name + "_den").c_str()) };
}

std::pair<z3::expr, z3::expr> Z3Translator::get_poly_var(SymbolId id) 
{
    std::string name = get_var_name(id);
    z3::sort arr_sort = ctx_.array_sort(ctx_.int_sort(), ctx_.int_sort());
    return { ctx_.constant((name + "_num_arr").c_str(), arr_sort),
             ctx_.constant((name + "_den_arr").c_str(), arr_sort) };
}

std::pair<z3::expr, z3::expr> Z3Translator::make_rat(z3::expr n, z3::expr d) 
{
    z3::expr pos = d > 0;
    return { z3::ite(pos, n, -n), z3::ite(pos, d, -d) };
}