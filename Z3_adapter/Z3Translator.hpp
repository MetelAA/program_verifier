#pragma once
#include <z3++.h>
#include "wp_calculator.hpp"
#include <unordered_map>
#include <string>
#include <stdexcept>

class Z3Translator 
{
public:
    using SymbolTable = std::unordered_map<SymbolId, std::pair<std::string, Type>>;

    Z3Translator(z3::context& ctx, const SymbolTable& symbols)
        : ctx_(ctx), symbols_(symbols) {}

    z3::expr translate(const FormulaPtr& f);

private:
    z3::context& ctx_;
    SymbolTable symbols_;
    
    std::unordered_map<SymbolId, z3::expr> overrides_;
    int fresh_counter_ = 0;

    z3::expr translate_formula(const FormulaPtr& f);
    z3::expr translate_expr_to_int(const ExpressionPtr& e);
    std::pair<z3::expr, z3::expr> translate_expr_to_rat(const ExpressionPtr& e);
    std::pair<z3::expr, z3::expr> translate_expr_to_poly(const ExpressionPtr& e);
    
    z3::expr translate_comparison(const Comparison& c);
    z3::expr translate_forall(const ForAll& node);

    z3::expr get_int_var(SymbolId id);
    std::pair<z3::expr, z3::expr> get_rat_var(SymbolId id);
    std::pair<z3::expr, z3::expr> get_poly_var(SymbolId id);
    std::string get_var_name(SymbolId id) const;
    
    std::pair<z3::expr, z3::expr> make_rat(z3::expr n, z3::expr d);
};