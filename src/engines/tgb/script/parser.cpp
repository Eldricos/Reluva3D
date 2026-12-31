// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/script/parser.h"

#include "common/text.h"
#include "engines/tgb/script/tokens.h"

#include <algorithm>
#include <array>
#include <optional>
#include <string_view>
#include <utility>

namespace reluva::tgb {

namespace {

using Kind = Expression::Kind;

// How far things may be within one another. The game's scripts stay well
// under it, and nothing that goes through them can then fill the stack.
constexpr int kDeepest = 500;

// What stands between two values, and what it makes of them. The program's
// rule is odd in one place: a join binds less than a sum but more than "<".
struct Between {
    std::string_view sign;
    int binds; ///< More binds first.
    Kind kind;
    Op op = Op::kReturn;
    char joiner = 0;
};

constexpr std::array<Between, 24> kBetween = {{
    {"||", 1, Kind::kLogic, Op::kGoIfNotZeroOrTake},
    {"&&", 2, Kind::kLogic, Op::kGoIfZeroOrTake},
    {"|", 3, Kind::kBits, Op::kBitOr},
    {"^", 4, Kind::kBits, Op::kBitXor},
    {"&", 5, Kind::kBits, Op::kBitAnd},
    {"==", 6, Kind::kCompare, Op::kEqual},
    {"!=", 6, Kind::kCompare, Op::kNotEqual},
    {"<", 7, Kind::kCompare, Op::kLess},
    {">", 7, Kind::kCompare, Op::kGreater},
    {"<=", 7, Kind::kCompare, Op::kLessOrEqual},
    {">=", 7, Kind::kCompare, Op::kGreaterOrEqual},
    {"@", 8, Kind::kJoin},
    {"SPC", 8, Kind::kJoin, Op::kReturn, ' '},
    {"TAB", 8, Kind::kJoin, Op::kReturn, '\t'},
    {"NL", 8, Kind::kJoin, Op::kReturn, '\n'},
    {"$=", 8, Kind::kSame},
    {"!$=", 8, Kind::kSame},
    {"<<", 9, Kind::kBits, Op::kShiftLeft},
    {">>", 9, Kind::kBits, Op::kShiftRight},
    {"+", 10, Kind::kSum, Op::kAdd},
    {"-", 10, Kind::kSum, Op::kSubtract},
    {"*", 11, Kind::kSum, Op::kMultiply},
    {"/", 11, Kind::kSum, Op::kDivide},
    {"%", 11, Kind::kBits, Op::kRemainder},
}};

struct Change {
    std::string_view sign;
    Op op;
};

constexpr std::array<Change, 10> kChanges = {{
    {"+=", Op::kAdd},
    {"-=", Op::kSubtract},
    {"*=", Op::kMultiply},
    {"/=", Op::kDivide},
    {"%=", Op::kRemainder},
    {"&=", Op::kBitAnd},
    {"|=", Op::kBitOr},
    {"^=", Op::kBitXor},
    {"<<=", Op::kShiftLeft},
    {">>=", Op::kShiftRight},
}};

// Every method that reads something gives an empty pointer, or false, at
// what isn't TorqueScript; the token it stopped at has the line.
class Parser {
public:
    explicit Parser(std::string_view text) : _tokens(scriptTokens(text)) {}

    ParsedScript parse() {
        ParsedScript script;
        while (peek().kind != Token::Kind::kEnd)
            if (!readTopStatement(script.statements)) {
                script.statements.clear();
                script.errorLine = peek().line;
                break;
            }
        return script;
    }

private:
    const Token &peek(size_t ahead = 0) const { return _tokens[std::min(_at + ahead, _tokens.size() - 1)]; }
    bool take(std::string_view wanted) {
        if (!peek().is(wanted))
            return false;
        _at++;
        return true;
    }
    std::optional<std::string> takeName() {
        if (peek().kind != Token::Kind::kName)
            return std::nullopt;
        return _tokens[_at++].text;
    }

    // Statements.

    bool readTopStatement(Statements &out) {
        if (peek().is("function"))
            return readFunction(out, "");
        if (peek().is("package"))
            return readPackage(out);
        return readStatement(out);
    }

    bool readPackage(Statements &out) {
        take("package");
        const std::optional<std::string> name = takeName();
        if (!name || !take("{"))
            return false;
        do
            if (!readFunction(out, *name))
                return false;
        while (!take("}"));
        return take(";");
    }

    bool readFunction(Statements &out, const std::string &package) {
        if (!take("function"))
            return false;
        Statement function;
        function.kind = Statement::Kind::kFunction;
        function.line = peek().line;
        function.package = package;
        std::optional<std::string> name = takeName();
        if (name && take("::")) {
            function.space = *name;
            name = takeName();
        }
        if (!name || !take("("))
            return false;
        function.name = *name;
        while (peek().kind == Token::Kind::kVariable) {
            function.arguments.push_back(_tokens[_at++].text);
            if (!peek().is(")") && (!take(",") || peek().kind != Token::Kind::kVariable))
                return false;
        }
        if (!take(")") || !peek().is("{") || !readBody(function.body))
            return false;
        out.push_back(std::move(function));
        return true;
    }

    bool readDatablock(Statements &out) {
        take("datablock");
        auto made = std::make_shared<Expression>();
        made->kind = Kind::kNew;
        made->object = std::make_unique<Expression::NewObject>();
        Expression::NewObject &object = *made->object;
        object.isDatablock = true;
        const std::optional<std::string> className = takeName();
        if (!className || !take("("))
            return false;
        const std::optional<std::string> name = takeName();
        if (!name || (peek().is(":") && !readParent(object)) || !take(")") || !take("{"))
            return false;
        object.className = word(*className);
        object.name = word(*name);
        while (!take("}"))
            if (!readField(object))
                return false;
        if (object.fields.empty())
            return false;
        return addExpression(out, made);
    }

    // One statement, or several in braces.
    bool readBody(Statements &out) {
        if (!take("{"))
            return readStatement(out);
        while (!take("}"))
            if (!readStatement(out))
                return false;
        return true;
    }

    // Ends a statement of one expression.
    bool addExpression(Statements &out, ExpressionPtr value, Statement::Kind kind = Statement::Kind::kExpression) {
        Statement statement;
        statement.kind = kind;
        // Its line is the one that the program's compiler had come to: that of
        // the ";", unless it could tell the statement was over before it.
        const Token &last = _tokens[_at - 1];
        const bool isStep = value && value->kind == Kind::kChange && value->parts[1]->kind == Kind::kInteger &&
                            (last.is("++") || last.is("--"));
        const bool isObject = value && value->kind == Kind::kNew && !value->object->isDatablock && last.is("}");
        const bool isOver = kind == Statement::Kind::kExpression && (value->kind == Kind::kCall || isStep || isObject);
        statement.line = isOver ? last.line : peek().line;
        statement.value = std::move(value);
        if (!take(";"))
            return false;
        out.push_back(std::move(statement));
        return true;
    }

    bool readStatement(Statements &out) {
        const Deeper deeper(_deep);
        if (_deep > kDeepest)
            return false;
        if (peek().is("if"))
            return readIf(out);
        if (peek().is("while") || peek().is("for"))
            return readLoop(out);
        if (peek().is("switch") || peek().is("switch$"))
            return readSwitch(out);
        if (peek().is("datablock"))
            return readDatablock(out);
        if (take("break"))
            return addExpression(out, nullptr, Statement::Kind::kBreak);
        if (take("continue"))
            return addExpression(out, nullptr, Statement::Kind::kContinue);
        if (take("return")) {
            ExpressionPtr value;
            if (!peek().is(";") && !(value = readExpression()))
                return false;
            return addExpression(out, value, Statement::Kind::kReturn);
        }
        // Only what does something can stand by itself.
        const ExpressionPtr value = readOperand();
        if (!value || _inBrackets ||
            (value->kind != Kind::kAssign && value->kind != Kind::kChange && value->kind != Kind::kCall &&
             value->kind != Kind::kNew))
            return false;
        return addExpression(out, value);
    }

    bool readIf(Statements &out) {
        Statement statement;
        statement.kind = Statement::Kind::kIf;
        statement.line = peek().line;
        take("if");
        if (!readCondition(statement.value) || !readBody(statement.body))
            return false;
        if (take("else") && !readBody(statement.otherwise))
            return false;
        out.push_back(std::move(statement));
        return true;
    }

    bool readCondition(ExpressionPtr &out) { return take("(") && (out = readExpression()) && take(")"); }

    bool readLoop(Statements &out) {
        Statement statement;
        statement.kind = Statement::Kind::kLoop;
        statement.line = peek().line;
        if (take("while")) {
            if (!readCondition(statement.value))
                return false;
        } else {
            take("for");
            const auto part = [&](ExpressionPtr &value, std::string_view end) {
                return take(end) || ((value = readExpression()) && take(end));
            };
            if (!take("(") || !part(statement.first, ";") || !part(statement.value, ";") || !part(statement.next, ")"))
                return false;
        }
        if (!readBody(statement.body))
            return false;
        out.push_back(std::move(statement));
        return true;
    }

    // Each case is an `if` in the `else` of the one before, and works the value out again.
    bool readSwitch(Statements &out) {
        const bool isText = peek().is("switch$");
        _at++;
        ExpressionPtr value;
        if (!readCondition(value) || !take("{") || !peek().is("case"))
            return false;
        std::vector<Statement> cases;
        while (peek().is("case")) {
            Statement statement;
            statement.kind = Statement::Kind::kIf;
            statement.line = peek().line;
            take("case");
            std::vector<ExpressionPtr> tests;
            do {
                const ExpressionPtr with = readExpression();
                if (!with)
                    return false;
                tests.push_back(isText ? pair(Kind::kSame, value, with)
                                       : pair(Kind::kCompare, value, with, Op::kEqual));
            } while (take("or"));
            statement.value = tests.back();
            for (size_t n = tests.size() - 1; n-- > 0;)
                statement.value = pair(Kind::kLogic, tests[n], statement.value, Op::kGoIfNotZeroOrTake);
            if (!isWithin(statement.value) || !readCaseBody(statement.body))
                return false;
            cases.push_back(std::move(statement));
        }
        Statements last;
        if (take("default") && !readCaseBody(last))
            return false;
        if (!take("}"))
            return false;
        // The code of a switch goes as deep as it has cases.
        _deep += int(cases.size());
        const bool fits = _deep <= kDeepest;
        _deep -= int(cases.size());
        if (!fits)
            return false;
        for (size_t n = cases.size(); n-- > 0;) {
            cases[n].otherwise = std::move(last);
            last.clear();
            last.push_back(std::move(cases[n]));
        }
        out.push_back(std::move(last.front()));
        return true;
    }

    bool readCaseBody(Statements &out) {
        if (!take(":"))
            return false;
        while (!peek().is("case") && !peek().is("default") && !peek().is("}"))
            if (!readStatement(out))
                return false;
        return true;
    }

    // Expressions.

    static ExpressionPtr make(Kind kind, std::vector<ExpressionPtr> parts, Op op = Op::kReturn) {
        auto out = std::make_shared<Expression>();
        out->kind = kind;
        out->op = op;
        for (const ExpressionPtr &part : parts)
            out->depth = std::max(out->depth, part->depth + 1);
        out->parts = std::move(parts);
        return out;
    }
    static ExpressionPtr pair(Kind kind, ExpressionPtr a, ExpressionPtr b, Op op = Op::kReturn) {
        return make(kind, {std::move(a), std::move(b)}, op);
    }
    static ExpressionPtr word(const std::string &text, Kind kind = Kind::kName) {
        ExpressionPtr out = make(kind, {});
        out->text = text;
        return out;
    }
    static bool isWithin(const ExpressionPtr &expression) { return expression && expression->depth <= kDeepest; }

    // Counts how deep the reading is, for as long as it lasts.
    class Deeper {
    public:
        explicit Deeper(int &deep) : _deep(deep) { _deep++; }
        ~Deeper() { _deep--; }
        Deeper(const Deeper &) = delete;
        Deeper &operator=(const Deeper &) = delete;

    private:
        int &_deep;
    };

    // "a ? b : c ? d : e" is "(a ? b : c) ? d : e" here.
    ExpressionPtr readExpression() {
        const Deeper deeper(_deep);
        if (_deep > kDeepest)
            return nullptr;
        ExpressionPtr out = readBinary(1);
        while (out && take("?")) {
            const ExpressionPtr yes = readExpression();
            if (!yes || !take(":"))
                return nullptr;
            const ExpressionPtr no = readBinary(1);
            if (!no)
                return nullptr;
            out = make(Kind::kChoice, {out, yes, no});
            if (!isWithin(out))
                return nullptr;
        }
        _inBrackets = false;
        return out;
    }

    ExpressionPtr readBinary(int binds) {
        ExpressionPtr out = readUnary();
        while (out) {
            const Token &sign = peek();
            const Between *between = nullptr;
            for (const Between &one : kBetween)
                if (!between && one.binds >= binds && sign.is(one.sign))
                    between = &one;
            if (!between)
                break;
            const bool isNot = sign.is("!$=");
            _at++;
            const ExpressionPtr right = readBinary(between->binds + 1);
            if (!right)
                return nullptr;
            out = pair(between->kind, out, right, between->op);
            out->joiner = between->joiner;
            out->isNot = isNot;
            if (!isWithin(out))
                return nullptr;
        }
        return out;
    }

    ExpressionPtr readUnary() {
        const Deeper deeper(_deep);
        if (_deep > kDeepest)
            return nullptr;
        Kind kind = Kind::kNot;
        if (peek().is("~"))
            kind = Kind::kBitNot;
        else if (peek().is("-"))
            kind = Kind::kNegate;
        else if (!peek().is("!"))
            return readOperand();
        _at++;
        const ExpressionPtr part = readUnary();
        return part ? make(kind, {part}) : nullptr;
    }

    // A value, with what follows it: fields, methods, and an assignment,
    // which takes in all that's to its right wherever it stands.
    ExpressionPtr readOperand() {
        const bool brackets = peek().is("(");
        ExpressionPtr out = readFirst();
        _inBrackets = brackets;
        while (out && take(".")) {
            _inBrackets = false;
            const std::optional<std::string> name = takeName();
            if (!name)
                return nullptr;
            if (take("(")) {
                std::vector<ExpressionPtr> parts = {out};
                if (!readList(parts, ")"))
                    return nullptr;
                out = make(Kind::kCall, std::move(parts));
                out->call = Expression::CallKind::kMethod;
            } else {
                std::vector<ExpressionPtr> parts = {out};
                if (peek().is("[") && !readIndex(parts))
                    return nullptr;
                out = make(Kind::kField, std::move(parts));
            }
            out->text = *name;
            if (!isWithin(out))
                return nullptr;
        }
        if (!out || _inBrackets || (out->kind != Kind::kVariable && out->kind != Kind::kField))
            return out;
        return readAssignment(out);
    }

    ExpressionPtr readAssignment(const ExpressionPtr &to) {
        if (peek().is("++") || peek().is("--")) {
            const Op op = take("++") ? Op::kAdd : Op::kSubtract;
            if (op == Op::kSubtract)
                _at++;
            const ExpressionPtr one = make(Kind::kInteger, {});
            one->integer = 1;
            return pair(Kind::kChange, to, one, op);
        }
        Kind kind = Kind::kAssign;
        Op op = Op::kReturn;
        if (!peek().is("=")) {
            const Change *change = nullptr;
            for (const Change &one : kChanges)
                if (!change && peek().is(one.sign))
                    change = &one;
            if (!change)
                return to;
            kind = Kind::kChange;
            op = change->op;
        }
        _at++;
        const ExpressionPtr value = readExpression();
        return value ? pair(kind, to, value, op) : nullptr;
    }

    // Values with commas between, up to the end sign.
    bool readList(std::vector<ExpressionPtr> &out, std::string_view end) {
        if (take(end))
            return true;
        do {
            const ExpressionPtr value = readExpression();
            if (!value)
                return false;
            out.push_back(value);
        } while (take(","));
        return take(end);
    }

    // "[a, b]" is the one text "a_b".
    bool readIndex(std::vector<ExpressionPtr> &out) {
        std::vector<ExpressionPtr> parts;
        if (!take("[") || !readList(parts, "]") || parts.empty())
            return false;
        ExpressionPtr index = parts[0];
        for (size_t n = 1; n < parts.size(); n++) {
            index = pair(Kind::kJoin, index, parts[n]);
            index->joiner = '_';
        }
        out.push_back(index);
        return isWithin(index);
    }

    ExpressionPtr readFirst() {
        const Token token = peek();
        if (token.is("new"))
            return readNew();
        _at++;
        switch (token.kind) {
        case Token::Kind::kInteger:
        case Token::Kind::kNumber: {
            const ExpressionPtr out = make(token.kind == Token::Kind::kInteger ? Kind::kInteger : Kind::kNumber, {});
            out->integer = token.integer;
            out->number = token.number;
            return out;
        }
        case Token::Kind::kText:
        case Token::Kind::kTagged: {
            const ExpressionPtr out = word(token.text, token.kind == Token::Kind::kText ? Kind::kText : Kind::kTagged);
            out->line = token.line;
            return out;
        }
        case Token::Kind::kVariable: {
            const ExpressionPtr out = word(token.text, Kind::kVariable);
            if (peek().is("[") && !readIndex(out->parts))
                return nullptr;
            if (!out->parts.empty())
                out->depth = out->parts[0]->depth + 1;
            return out;
        }
        case Token::Kind::kName:
            return readNameOrCall(token.text);
        default:
            break;
        }
        if (token.is("true") || token.is("false")) {
            const ExpressionPtr out = make(Kind::kInteger, {});
            out->integer = token.is("true") ? 1 : 0;
            return out;
        }
        if (token.is("(")) {
            const ExpressionPtr out = readExpression();
            return out && take(")") ? out : nullptr;
        }
        _at--;
        return nullptr;
    }

    ExpressionPtr readNameOrCall(const std::string &first) {
        std::optional<std::string> name = first;
        std::string space;
        if (take("::")) {
            space = first;
            name = takeName();
            if (!name || !peek().is("("))
                return nullptr;
        }
        if (!take("(")) {
            const ExpressionPtr out = word(*name);
            out->line = peek().line;
            return out;
        }
        std::vector<ExpressionPtr> parts;
        if (!readList(parts, ")"))
            return nullptr;
        const ExpressionPtr out = make(Kind::kCall, std::move(parts));
        out->text = *name;
        out->space = space;
        if (text::equalsIgnoreCase(space, "Parent"))
            out->call = Expression::CallKind::kParent;
        return out;
    }

    ExpressionPtr readNew() {
        ExpressionPtr out = make(Kind::kNew, {});
        out->object = std::make_unique<Expression::NewObject>();
        return readObject(*out->object) ? out : nullptr;
    }

    bool readParent(Expression::NewObject &out) {
        const std::optional<std::string> parent = take(":") ? takeName() : std::nullopt;
        if (parent)
            out.parent = *parent;
        return parent.has_value();
    }

    bool readObject(Expression::NewObject &out) {
        const Deeper deeper(_deep);
        if (_deep > kDeepest || !take("new"))
            return false;
        if (take("(")) {
            if (!(out.className = readExpression()) || !take(")"))
                return false;
        } else {
            const std::optional<std::string> name = takeName();
            if (!name)
                return false;
            out.className = word(*name);
        }
        if (!take("("))
            return false;
        if (!peek().is(")") && !peek().is(":") && !(out.name = readExpression()))
            return false;
        if (peek().is(":") && !readParent(out))
            return false;
        if (take(",")) {
            if (!readList(out.arguments, ")") || out.arguments.empty())
                return false;
        } else if (!take(")")) {
            return false;
        }
        if (!take("{"))
            return true;
        while (!peek().is("}") && !peek().is("new"))
            if (!readField(out))
                return false;
        while (!take("}")) {
            out.children.emplace_back();
            if (!readObject(out.children.back()) || !take(";"))
                return false;
        }
        return true;
    }

    bool readField(Expression::NewObject &object) {
        Expression::NewObject::Field field;
        std::vector<ExpressionPtr> index;
        if (take("datablock")) {
            field.name = "datablock";
        } else {
            const std::optional<std::string> name = takeName();
            if (!name || (peek().is("[") && !readIndex(index)))
                return false;
            field.name = *name;
        }
        if (!index.empty())
            field.index = index[0];
        if (!take("=") || !(field.value = readExpression()) || !take(";"))
            return false;
        object.fields.push_back(std::move(field));
        return true;
    }

    std::vector<Token> _tokens;
    size_t _at = 0;
    int _deep = 0;
    bool _inBrackets = false; // the operand read last was all in brackets, so nothing can be put in it
};

} // namespace

ParsedScript parseScript(std::string_view text) {
    return Parser(text).parse();
}

} // namespace reluva::tgb
