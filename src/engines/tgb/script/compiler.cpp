// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/script/compiler.h"

#include "common/text.h"
#include "engines/tgb/script/parser.h"
#include "engines/tgb/script/values.h"

#include <map>
#include <set>
#include <utility>

namespace reluva::tgb {

namespace {

using Kind = Expression::Kind;

// What a value is as the code has it, which says the stack it's on. kNone,
// for a variable or a field, is whatever is wanted of it; and where none is
// wanted, a value is worked out only for what it does.
enum class Type { kNone, kInteger, kNumber, kText };

bool isIntegerChange(Op op) {
    return op != Op::kAdd && op != Op::kSubtract && op != Op::kMultiply && op != Op::kDivide;
}

Type typeOf(const Expression &value) {
    switch (value.kind) {
    case Kind::kVariable:
    case Kind::kField:
        return Type::kNone;
    case Kind::kNumber:
    case Kind::kSum:
    case Kind::kNegate:
        return Type::kNumber;
    case Kind::kText:
    case Kind::kTagged:
    case Kind::kName:
    case Kind::kJoin:
    case Kind::kCall:
        return Type::kText;
    case Kind::kChoice:
        return typeOf(*value.parts[1]);
    case Kind::kAssign:
        return value.parts[0]->kind == Kind::kField ? Type::kText : typeOf(*value.parts[1]);
    case Kind::kChange:
        return isIntegerChange(value.op) ? Type::kInteger : Type::kNumber;
    default:
        return Type::kInteger;
    }
}

// One of the script's two sets of texts and numbers, each of them kept once.
struct Constants {
    std::string texts;
    std::vector<double> numbers;
    std::map<std::string, uint32_t> textPlaces;
    std::map<double, uint32_t> numberPlaces;

    uint32_t addText(const std::string &text) {
        const auto [found, isNew] = textPlaces.try_emplace(text, uint32_t(texts.size()));
        if (isNew)
            texts += text + '\0';
        return found->second;
    }
    uint32_t addNumber(double number) {
        const auto [found, isNew] = numberPlaces.try_emplace(number, uint32_t(numbers.size()));
        if (isNew)
            numbers.push_back(number);
        return found->second;
    }
};

class Compiler {
public:
    CompiledText compile(const Statements &statements) {
        addStatements(statements);
        add(Op::kReturn);
        // An argument that nothing in the script uses has no name in the code.
        for (const auto &[place, name] : _arguments)
            if (_namesUsed.count(text::toLower(name)))
                _parts.names[place] = _outside.addText(name);
        collectMessages(statements);
        _parts.texts = std::move(_outside.texts);
        _parts.numbers = std::move(_outside.numbers);
        _parts.functionTexts = std::move(_inside.texts);
        _parts.functionNumbers = std::move(_inside.numbers);
        CompiledText out;
        out.script = CompiledScript(std::move(_parts));
        out.messages = std::move(_messages);
        return out;
    }

private:
    struct Loop {
        std::vector<size_t> breaks; // the operands of their jumps, to be filled in
        std::vector<size_t> continues;
    };

    // Code.

    uint32_t here() const { return uint32_t(_parts.code.size()); }
    void add(Op op) { _parts.code.push_back(uint32_t(op)); }
    void add(Op op, uint32_t operand) {
        add(op);
        _parts.code.push_back(operand);
    }
    void addName(const std::string &name) {
        if (!name.empty()) {
            _parts.names[here()] = _outside.addText(name);
            _namesUsed.insert(text::toLower(name));
        }
        _parts.code.push_back(0);
    }
    void add(Op op, const std::string &name) {
        add(op);
        addName(name);
    }
    Constants &constants() { return _inFunction ? _inside : _outside; }
    void addText(const std::string &text, Op op = Op::kText) { add(op, constants().addText(text)); }

    // A jump to be sent somewhere later: its operand's place.
    size_t addJump(Op op) {
        add(op, 0);
        return _parts.code.size() - 1;
    }
    void land(size_t jump) { _parts.code[jump] = here(); }
    void land(const std::vector<size_t> &jumps) {
        for (const size_t jump : jumps)
            land(jump);
    }

    // Statements.

    void addStatements(const Statements &statements) {
        for (const Statement &statement : statements)
            addStatement(statement);
    }

    void addStatement(const Statement &statement) {
        const bool isJump = statement.kind == Statement::Kind::kBreak || statement.kind == Statement::Kind::kContinue;
        if (isJump && _loops.empty())
            return;
        if (_inFunction)
            _parts.lineMarks.push_back({statement.line, here()});
        switch (statement.kind) {
        case Statement::Kind::kExpression:
            addValue(*statement.value, Type::kNone);
            break;
        case Statement::Kind::kIf:
            addIf(statement);
            break;
        case Statement::Kind::kLoop:
            addLoop(statement);
            break;
        case Statement::Kind::kReturn:
            if (statement.value)
                addValue(*statement.value, Type::kText);
            add(Op::kReturn);
            break;
        case Statement::Kind::kBreak:
            _loops.back().breaks.push_back(addJump(Op::kGo));
            break;
        case Statement::Kind::kContinue:
            _loops.back().continues.push_back(addJump(Op::kGo));
            break;
        case Statement::Kind::kFunction:
            addFunction(statement);
            break;
        }
    }

    // Tests a value, and jumps if it is, or isn't, 0. No value is true.
    size_t addTest(const ExpressionPtr &value, bool jumpIfTrue) {
        const bool isInteger = !value || typeOf(*value) == Type::kInteger;
        if (value)
            addValue(*value, isInteger ? Type::kInteger : Type::kNumber);
        else
            add(Op::kInteger, 1);
        if (isInteger)
            return addJump(jumpIfTrue ? Op::kGoIfNotZero : Op::kGoIfZero);
        return addJump(jumpIfTrue ? Op::kGoIfNumber : Op::kGoIfNumberZero);
    }

    void addIf(const Statement &statement) {
        const size_t otherwise = addTest(statement.value, false);
        addStatements(statement.body);
        if (statement.otherwise.empty()) {
            land(otherwise);
            return;
        }
        const size_t end = addJump(Op::kGo);
        land(otherwise);
        addStatements(statement.otherwise);
        land(end);
    }

    void addLoop(const Statement &statement) {
        if (statement.first)
            addValue(*statement.first, Type::kNone);
        const size_t end = addTest(statement.value, false);
        const uint32_t start = here();
        _loops.emplace_back();
        addStatements(statement.body);
        const Loop loop = std::move(_loops.back());
        _loops.pop_back();
        land(loop.continues);
        if (statement.next)
            addValue(*statement.next, Type::kNone);
        _parts.code[addTest(statement.value, true)] = start;
        land(end);
        land(loop.breaks);
    }

    void addFunction(const Statement &function) {
        add(Op::kDeclareFunction, function.name);
        addName(function.space);
        addName(function.package);
        _parts.code.push_back(function.body.empty() ? 0 : 1);
        const size_t end = _parts.code.size();
        _parts.code.push_back(0);
        _parts.code.push_back(uint32_t(function.arguments.size()));
        for (const std::string &argument : function.arguments) {
            _arguments.emplace_back(here(), argument);
            _parts.code.push_back(0);
        }
        _inFunction = true;
        addStatements(function.body);
        _inFunction = false;
        add(Op::kReturn);
        land(end);
    }

    // Values.

    // From the stack that a value is on to the one it's wanted on.
    void convert(Type from, Type to) {
        if (from == to)
            return;
        switch (from) {
        case Type::kInteger:
            add(to == Type::kNumber ? Op::kIntegerToNumber : to == Type::kText ? Op::kIntegerToText : Op::kDropInteger);
            break;
        case Type::kNumber:
            add(to == Type::kInteger ? Op::kNumberToInteger : to == Type::kText ? Op::kNumberToText : Op::kDropNumber);
            break;
        case Type::kText:
            add(to == Type::kInteger ? Op::kTextToInteger : to == Type::kNumber ? Op::kTextToNumber : Op::kDropText);
            break;
        case Type::kNone:
            break;
        }
    }

    void addConstant(const Expression &value, Type wanted) {
        if (wanted == Type::kNone)
            return;
        if (wanted == Type::kText) {
            if (value.kind == Kind::kName)
                add(Op::kName, value.text);
            else if (value.kind == Kind::kTagged)
                addText(value.text, Op::kTaggedText);
            else
                addText(value.kind == Kind::kInteger  ? integerText(value.integer)
                        : value.kind == Kind::kNumber ? numberText(value.number)
                                                      : value.text);
            return;
        }
        double number = value.number;
        if (value.kind == Kind::kInteger) {
            number = int32_t(value.integer);
        } else if (value.kind != Kind::kNumber) {
            number = writtenNumber(value.text);
            if (number == 0 && !text::equalsIgnoreCase(value.text, "false"))
                _zeros.insert(&value);
        }
        if (wanted == Type::kNumber)
            add(Op::kNumber, constants().addNumber(number));
        else
            add(Op::kInteger, value.kind == Kind::kInteger ? value.integer : uint32_t(uint64_t(wholeNumber(number))));
    }

    // Goes to an array's variable: its name and the index are one name.
    void addArray(const Expression &variable, Op op) {
        add(Op::kName, variable.text);
        add(Op::kNextText);
        addValue(*variable.parts[0], Type::kText);
        add(Op::kJoinText);
        add(op);
    }

    // Goes to a field, of the object being made if `object` is null.
    void addField(const Expression *object, const std::string &name, const Expression *index) {
        if (index) {
            addValue(*index, Type::kText);
            add(Op::kNextText);
        }
        if (object) {
            addValue(*object, Type::kText);
            add(Op::kObject);
        } else {
            add(Op::kNewObject);
        }
        add(Op::kField, name);
        if (index) {
            add(Op::kPreviousText);
            add(Op::kFieldIndex);
        }
    }
    void addField(const Expression &field) {
        addField(field.parts[0].get(), field.text, field.parts.size() > 1 ? field.parts[1].get() : nullptr);
    }

    void addRead(const Expression &value, Type wanted) {
        if (wanted == Type::kNone)
            return;
        const bool isField = value.kind == Kind::kField;
        if (isField)
            addField(value);
        else if (!value.parts.empty())
            addArray(value, Op::kNamedVariable);
        else
            add(Op::kVariable, value.text);
        if (wanted == Type::kInteger)
            add(isField ? Op::kFieldToInteger : Op::kVariableToInteger);
        else if (wanted == Type::kNumber)
            add(isField ? Op::kFieldToNumber : Op::kVariableToNumber);
        else
            add(isField ? Op::kFieldToText : Op::kVariableToText);
    }

    void addAssignment(const Expression &value, Type wanted) {
        const Expression &to = *value.parts[0];
        if (to.kind == Kind::kField) {
            addValue(*value.parts[1], Type::kText);
            add(Op::kNextText);
            addField(to);
            add(Op::kPreviousText);
            add(Op::kTextToField);
            convert(Type::kText, wanted);
            return;
        }
        Type type = typeOf(*value.parts[1]);
        if (type == Type::kNone)
            type = wanted == Type::kNone ? Type::kText : wanted;
        addValue(*value.parts[1], type);
        if (to.parts.empty()) {
            add(Op::kMakeVariable, to.text);
        } else {
            if (type == Type::kText)
                add(Op::kNextText);
            addArray(to, Op::kMakeNamedVariable);
            if (type == Type::kText)
                add(Op::kPreviousText);
        }
        add(type == Type::kInteger  ? Op::kIntegerToVariable
            : type == Type::kNumber ? Op::kNumberToVariable
                                    : Op::kTextToVariable);
        convert(type, wanted);
    }

    void addChange(const Expression &value, Type wanted) {
        const Expression &to = *value.parts[0];
        const Type type = typeOf(value);
        const bool isInteger = type == Type::kInteger;
        addValue(*value.parts[1], type);
        if (to.kind == Kind::kField) {
            addField(to);
            add(isInteger ? Op::kFieldToInteger : Op::kFieldToNumber);
            add(value.op);
            add(isInteger ? Op::kIntegerToField : Op::kNumberToField);
        } else {
            if (to.parts.empty())
                add(Op::kMakeVariable, to.text);
            else
                addArray(to, Op::kMakeNamedVariable);
            add(isInteger ? Op::kVariableToInteger : Op::kVariableToNumber);
            add(value.op);
            add(isInteger ? Op::kIntegerToVariable : Op::kNumberToVariable);
        }
        convert(type, wanted);
    }

    void addArgument(const Expression &value) {
        addValue(value, Type::kText);
        add(Op::kEndArgument);
    }

    void addCall(const Expression &call) {
        add(Op::kStartCall);
        for (const ExpressionPtr &part : call.parts)
            addArgument(*part);
        // Only a function is known before the call, and so looked for once.
        add(call.call == Expression::CallKind::kFunction ? Op::kFindAndCall : Op::kCall, call.text);
        addName(call.space);
        _parts.code.push_back(uint32_t(call.call));
    }

    void addObject(const Expression::NewObject &object, bool isOutermost) {
        const uint32_t flag = isOutermost ? 1 : 0;
        if (isOutermost)
            add(Op::kInteger, 0); // the group to put it in: none yet
        add(Op::kStartCall);
        addArgument(*object.className);
        if (object.name) {
            addArgument(*object.name);
        } else {
            addText("");
            add(Op::kEndArgument);
        }
        for (const ExpressionPtr &argument : object.arguments)
            addArgument(*argument);
        add(Op::kCreateObject, object.parent);
        _parts.code.push_back(object.isDatablock ? 1 : 0);
        const size_t end = _parts.code.size();
        _parts.code.push_back(0);
        for (const Expression::NewObject::Field &field : object.fields) {
            addValue(*field.value, Type::kText);
            add(Op::kNextText);
            addField(nullptr, field.name, field.index.get());
            add(Op::kPreviousText);
            add(Op::kTextToField);
            add(Op::kDropText);
        }
        add(Op::kRegisterObject, flag);
        for (const Expression::NewObject &child : object.children)
            addObject(child, false);
        add(Op::kFinishObject, flag);
        land(end);
    }

    void addJoin(const Expression &value, Op next) {
        addValue(*value.parts[0], Type::kText);
        if (next == Op::kNextTextAfterCharacter)
            add(next, uint32_t(value.joiner));
        else
            add(next);
        addValue(*value.parts[1], Type::kText);
    }

    void addValue(const Expression &value, Type wanted) {
        switch (value.kind) {
        case Kind::kInteger:
        case Kind::kNumber:
        case Kind::kText:
        case Kind::kTagged:
        case Kind::kName:
            addConstant(value, wanted);
            return;
        case Kind::kVariable:
        case Kind::kField:
            addRead(value, wanted);
            return;
        case Kind::kAssign:
            addAssignment(value, wanted);
            return;
        case Kind::kChange:
            addChange(value, wanted);
            return;
        case Kind::kChoice: {
            const size_t no = addTest(value.parts[0], false);
            addValue(*value.parts[1], wanted);
            const size_t end = addJump(Op::kGo);
            land(no);
            addValue(*value.parts[2], wanted);
            land(end);
            return;
        }
        case Kind::kSum:
        case Kind::kCompare:
        case Kind::kBits: {
            const Type type = value.kind == Kind::kBits ? Type::kInteger : Type::kNumber;
            addValue(*value.parts[1], type);
            addValue(*value.parts[0], type);
            add(value.op);
            break;
        }
        case Kind::kLogic: {
            addValue(*value.parts[0], Type::kInteger);
            const size_t end = addJump(value.op);
            addValue(*value.parts[1], Type::kInteger);
            land(end);
            break;
        }
        case Kind::kJoin:
            addJoin(value, !value.joiner         ? Op::kNextText
                           : value.joiner == '_' ? Op::kNextTextAfterUnderscore
                                                 : Op::kNextTextAfterCharacter);
            add(Op::kJoinText);
            break;
        case Kind::kSame:
            addJoin(value, Op::kNextTextAfterNul);
            add(Op::kCompareText);
            if (value.isNot)
                add(Op::kNot);
            break;
        case Kind::kNot: {
            const Type type = typeOf(*value.parts[0]);
            const bool isInteger = type == Type::kInteger || type == Type::kNone;
            addValue(*value.parts[0], isInteger ? Type::kInteger : Type::kNumber);
            add(isInteger ? Op::kNot : Op::kNotNumber);
            break;
        }
        case Kind::kBitNot:
            // The program's compiler puts a text on the numbers' stack here,
            // where the operation doesn't look for it.
            addValue(*value.parts[0], typeOf(*value.parts[0]) == Type::kText ? Type::kNumber : Type::kInteger);
            add(Op::kBitNot);
            break;
        case Kind::kNegate:
            addValue(*value.parts[0], Type::kNumber);
            add(Op::kNegate);
            break;
        case Kind::kCall:
            addCall(value);
            break;
        case Kind::kNew:
            addObject(*value.object, true);
            break;
        }
        convert(typeOf(value), wanted);
    }

    // Messages: the program's compiler goes through a script once to give
    // them, in an order that isn't that of the code.

    void collectMessages(const Statements &statements, bool inLoop = false) {
        for (const Statement &statement : statements) {
            const bool isLoop = statement.kind == Statement::Kind::kLoop;
            if (statement.kind == Statement::Kind::kBreak && !inLoop)
                _messages.push_back({statement.line, "break outside of loop... ignoring."});
            if (statement.kind == Statement::Kind::kContinue && !inLoop)
                _messages.push_back({statement.line, "continue outside of loop... ignoring."});
            collectMessages(statement.first.get());
            collectMessages(statement.value.get());
            collectMessages(statement.body, inLoop || isLoop);
            collectMessages(statement.next.get());
            collectMessages(statement.otherwise, inLoop);
        }
    }

    void collectMessages(const Expression::NewObject &object) {
        for (const ExpressionPtr &argument : object.arguments)
            collectMessages(argument.get());
        collectMessages(object.name.get());
        collectMessages(object.className.get());
        for (const Expression::NewObject::Field &field : object.fields) {
            collectMessages(field.value.get());
            collectMessages(field.index.get());
        }
        for (const Expression::NewObject &child : object.children)
            collectMessages(child);
    }

    void collectMessages(const Expression *value) {
        if (!value)
            return;
        if (_zeros.count(value))
            _messages.push_back({value->line, "string always evaluates to 0."});
        if (value->object)
            collectMessages(*value->object);
        const bool rightFirst = value->kind == Kind::kBits || value->kind == Kind::kCompare ||
                                value->kind == Kind::kLogic || value->kind == Kind::kAssign ||
                                value->kind == Kind::kChange;
        for (size_t n = 0; n < value->parts.size(); n++)
            collectMessages(value->parts[rightFirst ? value->parts.size() - 1 - n : n].get());
    }

    ScriptParts _parts;
    Constants _outside;
    Constants _inside; // functions'
    bool _inFunction = false;
    std::set<std::string> _namesUsed;                         // in lower case
    std::vector<std::pair<uint32_t, std::string>> _arguments; // of every function, and their places in the code
    std::vector<Loop> _loops;
    std::set<const Expression *> _zeros; // texts that are 0 where a number is wanted, which may be a mistake
    std::vector<CompiledText::Message> _messages;
};

} // namespace

CompiledText compileScript(std::string_view text) {
    const ParsedScript parsed = parseScript(text);
    if (parsed.errorLine) {
        CompiledText failed;
        failed.errorLine = parsed.errorLine;
        return failed;
    }
    return Compiler().compile(parsed.statements);
}

} // namespace reluva::tgb
