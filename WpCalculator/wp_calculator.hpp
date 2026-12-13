#pragma once

#include "ast.hpp"

class WpCalculator {
public:
    [[nodiscard]] FormulaPtr calculate(const Statement& s, const Formula& post) const;
    [[nodiscard]] FormulaPtr calculate(const Block& b, const Formula& post) const;
    [[nodiscard]] FormulaPtr calculate(const AnalyzedProgram& program) const;

    // Для VC Generator, в том числе Def(requires) и Def(условия while).
    [[nodiscard]] FormulaPtr def(const ExpressionPtr& e) const;
    [[nodiscard]] FormulaPtr def(const FormulaPtr& f) const;

private:
    FormulaPtr wp(const Statement& s, FormulaPtr post) const;
    FormulaPtr wp(const Block& b, FormulaPtr post) const;
    FormulaPtr assign(SymbolId id, const ExpressionPtr& value, const FormulaPtr& post) const;
    FormulaPtr substitute(const FormulaPtr& f, SymbolId id, const ExpressionPtr& value) const;
};
