#include "wp_calculator.hpp"
#include <iostream>
#include <stdexcept>

using E = ExpressionPtr;
using F = FormulaPtr;
constexpr Type Int{TypeKind::Int}, Rat{TypeKind::Rat}, Poly{TypeKind::Poly, 2};
E e(Expression::Node n, Type t = Int) { return std::make_shared<Expression>(Expression{n,t}); }
F f(Formula::Node n) { return std::make_shared<Formula>(Formula{n}); }
StatementPtr stmt(Statement::Node n) { return std::make_shared<Statement>(Statement{n}); }
E lit(int i) { return e(IntegerLiteral{std::to_string(i)}); }
F gt(E a, E b) { return f(Comparison{">",a,b}); }
template<class T, class P> const T& get(const P& p) { return std::get<T>(p->node); }

int count = 0;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(#x); ++count; } while(false)

int main() {
    WpCalculator wp;
    VariableReference X{"x",1}, Y{"y",2};
    auto x = e(X), y = e(Y), zero = lit(0);
    auto q = gt(x,zero), r = gt(y,zero);
    auto plus = e(BinaryExpression{"+",x,lit(2)});
    auto times = e(BinaryExpression{"*",x,lit(3)});
    Statement a{Assignment{X,plus}};
    auto single = wp.calculate(a,*q);
    CHECK(get<Comparison>(single).left == plus);
    CHECK(get<Comparison>(q).left == x);
    CHECK(get<Comparison>(wp.calculate(Block{},*q)).left == x);

    Block block{{stmt(Block{{stmt(a.node)}}),stmt(Assignment{Y,times})}};
    auto seq = wp.calculate(block,*r);
    auto product = get<Comparison>(seq).left;
    CHECK(get<BinaryExpression>(product).left == plus);
    CHECK(get<BinaryExpression>(product).op == "*");

    auto branch = wp.calculate(Statement{If{r,Block{{stmt(a.node)}},{}}},*q);
    auto yes = get<Implies>(get<And>(branch).left);
    auto no = get<Implies>(get<And>(branch).right);
    CHECK(yes.left == r && get<Comparison>(yes.right).left == plus);
    CHECK(get<Not>(no.left).operand == r && get<Comparison>(no.right).left == x);
    CHECK(get<And>(wp.calculate(Statement{Assert{r}},*q)).left == r);
    CHECK(get<Implies>(wp.calculate(Statement{Assume{r}},*q)).left == r);

    auto div = e(BinaryExpression{"div",x,y});
    auto pred = gt(div,zero);
    auto inner = While{q,pred,{}};
    auto outer = While{pred,r,Block{{stmt(inner)}}};
    CHECK(wp.calculate(Statement{outer},*q) == r);
    auto inv = wp.calculate(outer.body,*q);
    CHECK(get<And>(inv).right == pred);
    CHECK(get<Comparison>(get<And>(inv).left).left == y);
    for (auto node : {Statement::Node{Assert{pred}},Statement::Node{Assume{pred}},
                      Statement::Node{If{pred,{},{}}},Statement::Node{Assignment{Y,div}}}) {
        auto safe = get<And>(wp.calculate(Statement{node},*q)).left;
        CHECK(get<Comparison>(safe).op == ">" && get<Comparison>(safe).left == y);
    }
    CHECK(get<Comparison>(wp.def(e(BinaryExpression{"%",x,y}))).left == y);
    auto rational = e(RatConstructor{x,y},Rat);
    CHECK(get<Comparison>(wp.def(rational)).op == "!=");
    auto fraction = e(VariableReference{"a",4},Rat);
    auto nz = wp.def(e(BinaryExpression{"/",fraction,fraction},Rat));
    CHECK(get<BuiltinCall>(get<Comparison>(nz).left).name == "num");
    auto poly = e(VariableReference{"p",5},Poly);
    auto bounds = wp.def(e(BuiltinCall{"coeff",{poly,x}},Rat));
    CHECK(get<Comparison>(get<And>(bounds).left).right == x);
    CHECK(get<IntegerLiteral>(get<Comparison>(get<And>(bounds).right).right).value == "2");
    auto update = wp.def(e(BuiltinCall{"set_coeff",{poly,x,rational}},Poly));
    CHECK(get<Comparison>(get<And>(update).left).left == y);
    CHECK(std::holds_alternative<And>(get<And>(update).right->node));

    // Одноимённая переменная квантора с другим SymbolId.
    VariableReference bound{"x",7};
    auto quantified = f(ForAll{bound,Int,gt(x,e(bound))});
    auto sub = wp.calculate(a,*quantified);
    auto body = get<Comparison>(get<ForAll>(sub).body);
    CHECK(body.left == plus && get<VariableReference>(body.right).symbol == 7);
    auto shadow = wp.calculate(a,*f(ForAll{X,Int,q}));
    CHECK(get<ForAll>(shadow).body == q);
    auto all = wp.def(f(ForAll{Y,Int,f(Not{pred})}));
    CHECK(get<ForAll>(all).variable.symbol == 2);
    CHECK(get<Comparison>(get<ForAll>(all).body).left == y);

    // ensures -> return -> команды -> инициализаторы в обратном порядке.
    AnalyzedProgram program{};
    program.symbols.push_back({8,"result",Int,SymbolKind::Result});
    auto& fn = program.program.function;
    fn.precondition = f(BooleanLiteral{false});
    auto result = e(ResultReference{8});
    fn.ensures = gt(result,lit(15));
    VariableReference Z{"z",3};
    fn.local_variables = {{Y,plus},{Z,y}};
    fn.body = Block{{stmt(Assignment{Z,e(BinaryExpression{"*",e(Z),lit(3)})})}};
    fn.return_statement = {e(Z)};
    auto final = wp.calculate(program);
    CHECK(get<BinaryExpression>(get<Comparison>(final).left).left == plus);
    CHECK(get<Comparison>(fn.ensures).left == result);
    fn.body = {};
    fn.local_variables.clear();
    fn.ensures = gt(e(BinaryExpression{"div",lit(1),result}),zero);
    fn.return_statement = {x};
    CHECK(get<Comparison>(get<And>(wp.calculate(program)).left).left == x);
    fn.ensures = q;
    fn.return_statement = {div};
    CHECK(get<Comparison>(get<And>(wp.calculate(program)).left).left == y);
    fn.return_statement = {x};
    fn.local_variables = {{Z,div}};
    CHECK(get<Comparison>(get<And>(wp.calculate(program)).left).left == y);

    for (auto invalid : {Statement::Node{While{q,nullptr,{}}},
                         Statement::Node{Assignment{{"x",std::nullopt},x}},
                         Statement::Node{Assignment{X,e(BuiltinCall{"bad",{}})}}}) {
        bool rejected = false;
        try { (void)wp.calculate(Statement{invalid},*q); }
        catch (const std::invalid_argument&) { rejected = true; }
        CHECK(rejected);
    }
    std::cout << count << " checks passed\n";
}
