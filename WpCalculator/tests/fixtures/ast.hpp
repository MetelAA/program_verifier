#pragma once

// Только для модульных тестов. Заменяется общим заголовком AST проекта.
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

using SymbolId = std::uint64_t;
struct SourceLocation { std::size_t line, column; };
struct SourceSpan { SourceLocation begin, end; };

enum class TypeKind { Int, Rat, Poly };
struct Type {
    TypeKind kind;
    std::size_t degree = 0;
};

struct Expression;
struct Formula;
using ExpressionPtr = std::shared_ptr<const Expression>;
using FormulaPtr = std::shared_ptr<const Formula>;

struct IntegerLiteral { std::string value; };
struct VariableReference {
    std::string name;
    std::optional<SymbolId> symbol;
    SourceSpan span{};
};
struct ResultReference { std::optional<SymbolId> symbol; };
struct UnaryExpression { std::string op; ExpressionPtr operand; };
struct BinaryExpression { std::string op; ExpressionPtr left, right; };
struct BuiltinCall { std::string name; std::vector<ExpressionPtr> arguments; };
struct RatConstructor { ExpressionPtr numerator, denominator; };

struct Expression {
    using Node = std::variant<IntegerLiteral, VariableReference, ResultReference,
                              UnaryExpression, BinaryExpression, BuiltinCall, RatConstructor>;
    Node node;
    std::optional<Type> type;
    SourceSpan span{};
};

struct BooleanLiteral { bool value; };
struct Comparison { std::string op; ExpressionPtr left, right; };
struct Not { FormulaPtr operand; };
struct And { FormulaPtr left, right; };
struct Or { FormulaPtr left, right; };
struct Implies { FormulaPtr left, right; };
struct ForAll { VariableReference variable; Type type; FormulaPtr body; };

struct Formula {
    using Node = std::variant<BooleanLiteral, Comparison, Not, And, Or, Implies, ForAll>;
    Node node;
    SourceSpan span{};
};

struct Statement;
using StatementPtr = std::shared_ptr<const Statement>;
struct Block { std::vector<StatementPtr> statements; SourceSpan span{}; };
struct Assignment { VariableReference target; ExpressionPtr value; };
struct If { FormulaPtr condition; Block then_block, else_block; };
struct While { FormulaPtr condition, invariant; Block body; };
struct Assert { FormulaPtr condition; };
struct Assume { FormulaPtr condition; };
struct Statement {
    using Node = std::variant<Assignment, Block, If, While, Assert, Assume>;
    Node node;
    SourceSpan span{};
};

struct VariableDeclaration { VariableReference variable; ExpressionPtr initializer; };
struct ReturnStatement { ExpressionPtr value; };
struct FunctionDeclaration {
    FormulaPtr precondition, ensures;
    std::vector<VariableDeclaration> local_variables;
    Block body;
    ReturnStatement return_statement;
};
struct Program { FunctionDeclaration function; SourceSpan span{}; };
enum class SymbolKind { Parameter, LocalVariable, Result, QuantifiedVariable };
struct Symbol {
    SymbolId id;
    std::string name;
    Type type;
    SymbolKind kind;
    SourceLocation declaration_location{};
};
struct AnalyzedProgram {
    Program program;
    std::vector<Symbol> symbols;
};
