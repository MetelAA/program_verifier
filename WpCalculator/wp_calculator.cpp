#include "wp_calculator.hpp"

#include <functional>
#include <stdexcept>
#include <unordered_map>
#include <utility>

namespace {
using E = ExpressionPtr;
using F = FormulaPtr;

void check(bool ok, const char* message) {
    if (!ok) throw std::invalid_argument(message);
}

SymbolId symbol(const std::optional<SymbolId>& id) {
    check(id.has_value(), "Не задан SymbolId");
    return *id;
}

F form(Formula::Node node, SourceSpan span = {}) {
    return std::make_shared<Formula>(Formula{std::move(node), span});
}

E number(std::size_t n) {
    return std::make_shared<Expression>(
        Expression{IntegerLiteral{std::to_string(n)}, Type{TypeKind::Int}, {}});
}

F truth() {
    static const F yes = form(BooleanLiteral{true});
    return yes;
}

bool is_true(const F& f) {
    const auto* b = std::get_if<BooleanLiteral>(&f->node);
    return b && b->value;
}

F conjunction(const F& a, const F& b) {
    check(a && b, "Пустой операнд конъюнкции");
    if (is_true(a)) return b;
    if (is_true(b)) return a;
    return form(And{a, b});
}

F nonzero(const E& e) {
    return form(Comparison{"!=", e, number(0)});
}
} // namespace

F WpCalculator::calculate(const Statement& s, const Formula& post) const {
    return wp(s, std::make_shared<Formula>(post));
}

F WpCalculator::calculate(const Block& b, const Formula& post) const {
    return wp(b, std::make_shared<Formula>(post));
}

F WpCalculator::calculate(const AnalyzedProgram& program) const {
    const auto& fn = program.program.function;
    std::optional<SymbolId> result;
    for (const auto& entry : program.symbols) {
        if (entry.kind == SymbolKind::Result) {
            check(!result, "Несколько символов result");
            result = entry.id;
        }
    }
    check(result.has_value(), "Отсутствует символ result");

    // requires учитывается отдельно в VC Generator.
    F q = conjunction(def(fn.ensures), fn.ensures);
    q = assign(*result, fn.return_statement.value, q);
    q = wp(fn.body, q);
    const auto& locals = fn.local_variables;
    for (auto it = locals.rbegin(); it != locals.rend(); ++it)
        q = assign(symbol(it->variable.symbol), it->initializer, q);
    return q;
}

F WpCalculator::assign(SymbolId id, const E& value, const F& post) const {
    const auto safe = def(value);
    return conjunction(safe, substitute(post, id, value));
}

F WpCalculator::wp(const Block& b, F post) const {
    for (auto it = b.statements.rbegin(); it != b.statements.rend(); ++it) {
        check(*it != nullptr, "Пустая команда в блоке");
        post = wp(**it, post);
    }
    return post;
}

F WpCalculator::wp(const Statement& s, F post) const {
    const auto& node = s.node;
    if (auto a = std::get_if<Assignment>(&node))
        return assign(symbol(a->target.symbol), a->value, post);
    if (auto b = std::get_if<Block>(&node)) return wp(*b, post);
    if (auto i = std::get_if<If>(&node)) {
        const F& b = i->condition;
        auto safe = def(b);
        auto yes = form(Implies{b, wp(i->then_block, post)});
        auto no = form(Implies{form(Not{b}), wp(i->else_block, post)});
        return conjunction(safe, conjunction(yes, no));
    }
    if (auto w = std::get_if<While>(&node)) {
        check(w->invariant != nullptr, "Нет инварианта while");
        check(w->condition != nullptr, "Нет условия while");
        // Сохранение, выход и безопасность условия проверяет VC Generator.
        return conjunction(def(w->invariant), w->invariant);
    }
    if (auto a = std::get_if<Assert>(&node)) {
        auto safe = def(a->condition);
        return conjunction(safe, conjunction(a->condition, post));
    }
    if (auto a = std::get_if<Assume>(&node)) {
        auto safe = def(a->condition);
        return conjunction(safe, form(Implies{a->condition, post}));
    }
    throw std::invalid_argument("Неизвестная команда");
}

F WpCalculator::def(const E& e) const {
    check(e && e->type, "Отсутствует выражение или его тип");
    const auto& node = e->node;
    if (std::holds_alternative<IntegerLiteral>(node)) return truth();
    if (auto v = std::get_if<VariableReference>(&node)) {
        symbol(v->symbol);
        return truth();
    }
    if (auto r = std::get_if<ResultReference>(&node)) {
        symbol(r->symbol);
        return truth();
    }
    if (auto u = std::get_if<UnaryExpression>(&node)) {
        check(u->op == "+" || u->op == "-", "Неизвестная унарная операция");
        return def(u->operand);
    }
    if (auto b = std::get_if<BinaryExpression>(&node)) {
        auto safe = conjunction(def(b->left), def(b->right));
        const auto& op = b->op;
        if (op == "div" || op == "%")
            return conjunction(safe, form(Comparison{">", b->right, number(0)}));
        if (op == "/") {
            // Для корректной дроби проверка b != 0 равносильна num(b) != 0.
            E num = std::make_shared<Expression>(Expression{
                BuiltinCall{"num", {b->right}}, Type{TypeKind::Int}, b->right->span});
            return conjunction(safe, nonzero(num));
        }
        check(op == "+" || op == "-" || op == "*", "Неизвестная бинарная операция");
        return safe;
    }
    if (auto r = std::get_if<RatConstructor>(&node)) {
        auto safe = conjunction(def(r->numerator), def(r->denominator));
        return conjunction(safe, nonzero(r->denominator));
    }
    if (auto c = std::get_if<BuiltinCall>(&node)) {
        const auto& name = c->name;
        const auto& args = c->arguments;
        const bool simple = name == "abs" || name == "num" || name == "den" ||
                            name == "zero_poly" || name == "size";
        check(simple || name == "rat" || name == "coeff" || name == "set_coeff",
              "Неизвестная встроенная функция");
        const std::size_t arity = simple ? 1 : (name == "set_coeff" ? 3 : 2);
        check(args.size() == arity, "Неверное число аргументов");
        auto safe = truth();
        for (const auto& arg : args) safe = conjunction(safe, def(arg));
        if (simple) return safe;
        if (name == "rat") return conjunction(safe, nonzero(args[1]));

        const auto& type = *args[0]->type;
        check(type.kind == TypeKind::Poly, "Для индексации требуется poly[N]");
        auto lower = form(Comparison{"<=", number(0), args[1]});
        auto upper = form(Comparison{"<=", args[1], number(type.degree)});
        return conjunction(safe, conjunction(lower, upper));
    }
    throw std::invalid_argument("Неизвестное выражение");
}

F WpCalculator::def(const F& f) const {
    check(f != nullptr, "Отсутствует формула");
    const auto& node = f->node;
    if (std::holds_alternative<BooleanLiteral>(node)) return truth();
    if (auto c = std::get_if<Comparison>(&node)) {
        const auto& op = c->op;
        check(op == "=" || op == "!=" || op == "<" || op == ">" ||
              op == "<=" || op == ">=", "Неизвестная операция сравнения");
        return conjunction(def(c->left), def(c->right));
    }
    if (auto n = std::get_if<Not>(&node)) return def(n->operand);
    // VFY требует определённости обеих частей логических связок.
    if (auto a = std::get_if<And>(&node)) return conjunction(def(a->left), def(a->right));
    if (auto o = std::get_if<Or>(&node)) return conjunction(def(o->left), def(o->right));
    if (auto i = std::get_if<Implies>(&node)) return conjunction(def(i->left), def(i->right));
    if (auto q = std::get_if<ForAll>(&node)) {
        symbol(q->variable.symbol);
        check(q->type.kind == TypeKind::Int, "forall допускает только int");
        auto safe = def(q->body);
        if (is_true(safe)) return safe;
        return form(ForAll{q->variable, q->type, safe}, f->span);
    }
    throw std::invalid_argument("Неизвестная формула");
}

// Подстановка свободных вхождений. Идентификаторы всех объявлений уникальны.
// Кэш действует только для одной замены и сохраняет общие поддеревья.
F WpCalculator::substitute(const F& f, SymbolId id, const E& value) const {
    std::unordered_map<const Expression*, E> expressions;
    std::unordered_map<const Formula*, F> formulas;
    std::function<E(const E&)> expr = [&](const E& e) -> E {
        check(e && e->type, "Нет типизированного выражения");
        auto [it, fresh] = expressions.emplace(e.get(), e);
        if (!fresh) return it->second;
        E& out = it->second;
        auto node = e->node;
        if (auto v = std::get_if<VariableReference>(&node)) {
            if (symbol(v->symbol) == id) out = value;
            return out;
        }
        if (auto r = std::get_if<ResultReference>(&node)) {
            if (symbol(r->symbol) == id) out = value;
            return out;
        }
        if (std::holds_alternative<IntegerLiteral>(node)) return e;
        if (auto u = std::get_if<UnaryExpression>(&node)) u->operand = expr(u->operand);
        else if (auto b = std::get_if<BinaryExpression>(&node)) {
            b->left = expr(b->left);
            b->right = expr(b->right);
        } else if (auto c = std::get_if<BuiltinCall>(&node)) {
            for (auto& arg : c->arguments) arg = expr(arg);
        } else if (auto r = std::get_if<RatConstructor>(&node)) {
            r->numerator = expr(r->numerator);
            r->denominator = expr(r->denominator);
        } else throw std::invalid_argument("Неизвестное выражение");
        out = std::make_shared<Expression>(Expression{std::move(node), e->type, e->span});
        return out;
    };
    std::function<F(const F&)> replace = [&](const F& p) -> F {
        check(p != nullptr, "Нет формулы для подстановки");
        auto [it, fresh] = formulas.emplace(p.get(), p);
        if (!fresh) return it->second;
        F& out = it->second;
        auto node = p->node;
        auto both = [&](auto& op) {
            op.left = replace(op.left);
            op.right = replace(op.right);
        };
        if (std::holds_alternative<BooleanLiteral>(node)) return p;
        if (auto c = std::get_if<Comparison>(&node)) {
            c->left = expr(c->left);
            c->right = expr(c->right);
        } else if (auto n = std::get_if<Not>(&node)) n->operand = replace(n->operand);
        else if (auto a = std::get_if<And>(&node)) both(*a);
        else if (auto o = std::get_if<Or>(&node)) both(*o);
        else if (auto i = std::get_if<Implies>(&node)) both(*i);
        else if (auto q = std::get_if<ForAll>(&node)) {
            if (symbol(q->variable.symbol) == id) return p;
            q->body = replace(q->body);
        } else throw std::invalid_argument("Неизвестная формула");
        out = form(std::move(node), p->span);
        return out;
    };
    return replace(f);
}
