// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/lingo/interpreter.h"

#include "common/text.h"
#include "engines/director/lingo/built_in.h"
#include "engines/director/lingo/chunks.h"

#include <algorithm>
#include <cstddef>

namespace reluva::director {

namespace {

constexpr int kDeepest = 64;                // handlers calling handlers
constexpr size_t kMostOnTheStack = 1 << 16; // a loop that only pushes

/** What the operand of kGetNumbered and kSetNumbered chooses. */
enum PropertyKind { kOfSprite = 6, kOfPlayer = 7, kOfMember = 9 };
constexpr int kVariableParameter = 4; // what the operand of kDeleteChunk says it deletes from
constexpr int kPlaceScale = 8;        // a parameter is named by its place times this

struct NumberedProperty {
    int number;
    const char *name;
};

// The numbers used; the names are from the same scripts' source texts, or from what they do.
constexpr NumberedProperty kSpriteProperties[] = {
    {4, "castnum"}, {13, "loch"},      {14, "locv"},       {25, "visible"},
    {33, "loc"},    {35, "membernum"}, {36, "castlibnum"}, {37, "member"},
};
constexpr NumberedProperty kPlayerProperties[] = {{26, "soundlevel"}};
constexpr NumberedProperty kMemberProperties[] = {{10, "number"}, {17, "forecolor"}};

/** The name of a property by its number; empty for one that isn't known. */
std::string propertyName(int kind, int number) {
    const auto among = [&](const auto &properties) {
        for (const NumberedProperty &property : properties)
            if (property.number == number)
                return std::string(property.name);
        return std::string();
    };
    if (kind == kOfSprite)
        return among(kSpriteProperties);
    if (kind == kOfPlayer)
        return among(kPlayerProperties);
    return kind == kOfMember ? among(kMemberProperties) : std::string();
}

} // namespace

struct Interpreter::Call {
    const LoadedScript &script;
    const Handler &handler;
    const std::shared_ptr<Instance> &instance;
    std::vector<Value> parameters;
    std::vector<Value> locals;
    std::vector<Value> stack;
    // What was gathered for the next call or list, and whether its result is wanted.
    std::vector<Value> arguments;
    bool wantsResult = false;
    Value result;
    size_t next = 0;
    bool over = false;

    bool has(size_t count) const { return stack.size() >= count; }
    Value pop() {
        Value top = std::move(stack.back());
        stack.pop_back();
        return top;
    }
    void push(Value value) { stack.push_back(std::move(value)); }
};

Value Interpreter::run(const LoadedScript &script, const Handler &handler, const std::shared_ptr<Instance> &instance,
                       std::vector<Value> arguments) {
    const bool outer = _failed;
    _failed = false;
    Value result = execute(script, handler, instance, std::move(arguments));
    _failed = outer;
    return result;
}

bool Interpreter::runMovies(const std::string &name) {
    const MovieScripts::Found found = _scripts ? _scripts->find(name) : MovieScripts::Found();
    if (!found.handler)
        return false;
    run(found.from, *found.handler, nullptr, {});
    return true;
}

void Interpreter::fail(const std::string &why) {
    if (_failed)
        return;
    _failed = true;
    if (std::find(_reports.begin(), _reports.end(), why) == _reports.end())
        _reports.push_back(why);
}

std::vector<std::string> Interpreter::takeReports() {
    return std::move(_reports);
}

Value Interpreter::execute(const LoadedScript &script, const Handler &handler,
                           const std::shared_ptr<Instance> &instance, std::vector<Value> arguments) {
    if (_depth >= kDeepest) {
        fail("scripts call each other without end, at " + handler.name);
        return {};
    }
    // Held here, since the caller's may go while this runs: a frame's behaviours do when it is left.
    const LoadedScript held = script;
    const std::shared_ptr<Instance> me = instance;
    Call call{held, handler, me, std::move(arguments), {}, {}, {}, false, {}, 0, false};
    call.parameters.resize(handler.parameters.size());
    call.locals.resize(handler.locals.size());
    ++_depth;
    while (!call.over && !ending() && call.next < handler.code.size())
        step(call, handler.code[call.next++]);
    --_depth;
    return std::move(call.result);
}

void Interpreter::step(Call &call, const Instruction &i) {
    const auto need = [&](size_t count) {
        if (call.has(count) && call.stack.size() < kMostOnTheStack)
            return true;
        fail("a script is damaged, in " + call.handler.name);
        return false;
    };
    const auto binary = [&](auto what) {
        if (!need(2))
            return;
        const Value b = call.pop();
        const Value a = call.pop();
        call.push(what(a, b));
    };
    const auto jump = [&] {
        const auto &code = call.handler.code;
        const auto found = std::lower_bound(code.begin(), code.end(), i.operand,
                                            [](const Instruction &each, int at) { return int(each.at) < at; });
        call.next = size_t(found - code.begin());
    };
    const auto gather = [&](bool wantsResult) {
        const auto count = size_t(i.operand);
        if (!need(count))
            return;
        const auto from = call.stack.end() - ptrdiff_t(count);
        call.arguments.assign(std::make_move_iterator(from), std::make_move_iterator(call.stack.end()));
        call.stack.erase(from, call.stack.end());
        call.wantsResult = wantsResult;
    };
    const auto place = size_t(i.operand);
    switch (i.code) {
    case Opcode::kReturn:
        call.over = true;
        break;
    case Opcode::kPushZero:
        call.push(0);
        break;
    case Opcode::kPushNumber:
        call.push(i.operand);
        break;
    case Opcode::kPushLiteral:
        call.push(call.script.script->literals[place]);
        break;
    case Opcode::kMultiply:
        binary([](const Value &a, const Value &b) { return calculate(Operation::kMultiply, a, b); });
        break;
    case Opcode::kAdd:
        binary([](const Value &a, const Value &b) { return calculate(Operation::kAdd, a, b); });
        break;
    case Opcode::kSubtract:
        binary([](const Value &a, const Value &b) { return calculate(Operation::kSubtract, a, b); });
        break;
    case Opcode::kNegate:
        if (need(1))
            call.push(calculate(Operation::kSubtract, 0, call.pop()));
        break;
    case Opcode::kJoin:
        binary([](const Value &a, const Value &b) { return Value(a.text() + b.text()); });
        break;
    case Opcode::kLess:
        binary([](const Value &a, const Value &b) { return Value(less(a, b)); });
        break;
    case Opcode::kAtMost:
        binary([](const Value &a, const Value &b) { return Value(!less(b, a)); });
        break;
    case Opcode::kGreater:
        binary([](const Value &a, const Value &b) { return Value(less(b, a)); });
        break;
    case Opcode::kEquals:
        binary([](const Value &a, const Value &b) { return Value(equal(a, b)); });
        break;
    case Opcode::kDiffers:
        binary([](const Value &a, const Value &b) { return Value(!equal(a, b)); });
        break;
    case Opcode::kAnd:
        binary([](const Value &a, const Value &b) { return Value(a.isTrue() && b.isTrue()); });
        break;
    case Opcode::kOr:
        binary([](const Value &a, const Value &b) { return Value(a.isTrue() || b.isTrue()); });
        break;
    case Opcode::kNot:
        if (need(1))
            call.push(!call.pop().isTrue());
        break;
    case Opcode::kTakeChunk: {
        if (!need(9))
            break;
        const std::string text = call.pop().text();
        const ChunkExpression what = popChunk(call.stack);
        call.push(takeChunk(text, what));
        break;
    }
    case Opcode::kDeleteChunk:
        if (need(9))
            deleteFrom(call, i.operand);
        break;
    case Opcode::kCommandArguments:
        gather(false);
        break;
    case Opcode::kFunctionArguments:
        gather(true);
        break;
    case Opcode::kMakeList: {
        auto list = std::make_shared<List>();
        list->items = std::exchange(call.arguments, {});
        call.push(list);
        break;
    }
    case Opcode::kMakePropertyList: {
        auto list = std::make_shared<PropertyList>();
        std::vector<Value> parts = std::exchange(call.arguments, {});
        for (size_t at = 0; at + 1 < parts.size(); at += 2)
            list->items.emplace_back(std::move(parts[at]), std::move(parts[at + 1]));
        call.push(list);
        break;
    }
    case Opcode::kPushParameter:
        call.push(call.parameters[place]);
        break;
    case Opcode::kPushLocal:
        call.push(call.locals[place]);
        break;
    case Opcode::kSetParameter:
        if (need(1))
            call.parameters[place] = call.pop();
        break;
    case Opcode::kSetLocal:
        if (need(1))
            call.locals[place] = call.pop();
        break;
    case Opcode::kJump:
        jump();
        break;
    case Opcode::kJumpBack:
        jump();
        if (!_host.goOn())
            endAll();
        break;
    case Opcode::kJumpIfFalse:
        if (need(1) && !call.pop().isTrue())
            jump();
        break;
    case Opcode::kCallOwn: {
        const bool wanted = call.wantsResult;
        Value result =
            execute(call.script, call.script.script->handlers[place], call.instance, std::exchange(call.arguments, {}));
        if (wanted)
            call.push(std::move(result));
        break;
    }
    case Opcode::kCallObject:
        if (need(1))
            callByName(call, text::toLower(call.pop().text()));
        break;
    case Opcode::kGetNumbered:
        getNumbered(call, i.operand);
        break;
    case Opcode::kSetNumbered:
        setNumbered(call, i.operand);
        break;
    case Opcode::kCopy:
        if (need(place + 1))
            call.push(Value(call.stack[call.stack.size() - 1 - place]));
        break;
    case Opcode::kDrop:
        if (need(place))
            call.stack.resize(call.stack.size() - place);
        break;
    default:
        stepNamed(call, i, place < call.script.list->names().size() ? call.script.list->names()[place] : "");
        break;
    }
}

void Interpreter::stepNamed(Call &call, const Instruction &i, const std::string &name) {
    const std::string lower = text::toLower(name);
    const auto wants = [&](size_t count) {
        if (!call.has(count))
            fail("a script is damaged, in " + call.handler.name);
        return call.has(count);
    };
    const auto missing = [&] {
        if (!ending())
            fail("the property " + name + " isn't known, in " + call.handler.name);
    };
    // A property of the script itself; null, and a failure, if it is no object or has no such one.
    const auto own = [&]() -> Value * {
        if (call.instance)
            return &call.instance->properties[lower];
        fail("the property " + name + " is asked of a script that is no object, in " + call.handler.name);
        return nullptr;
    };
    Value value;
    switch (i.code) {
    case Opcode::kPushSymbol:
    case Opcode::kPushName:
        call.push(Symbol{name});
        break;
    case Opcode::kPushGlobal:
        call.push(_globals[lower]);
        break;
    case Opcode::kSetGlobal:
        if (wants(1))
            _globals[lower] = call.pop();
        break;
    case Opcode::kPushProperty:
        if (const Value *property = own())
            call.push(*property);
        break;
    case Opcode::kSetProperty:
        if (!wants(1))
            break;
        if (Value *property = own())
            *property = call.pop();
        break;
    case Opcode::kCall:
        callByName(call, lower);
        break;
    case Opcode::kPushThe:
    case Opcode::kGetMovieProperty:
        // The arguments are gathered before kPushThe, always none.
        call.arguments.clear();
        if (_host.get({}, lower, value))
            call.push(std::move(value));
        else
            missing();
        break;
    case Opcode::kGetObjectProperty: {
        if (!wants(1))
            break;
        const Value of = call.pop();
        if (const auto instance = of.object<Instance>())
            call.push(instance->properties[lower]);
        else if (_host.get(of, lower, value))
            call.push(std::move(value));
        else
            missing();
        break;
    }
    case Opcode::kSetObjectProperty: {
        if (!wants(2))
            break;
        value = call.pop();
        const Value of = call.pop();
        if (const auto instance = of.object<Instance>())
            instance->properties[lower] = std::move(value);
        else if (!_host.set(of, lower, value))
            missing();
        break;
    }
    default:
        fail("an instruction isn't known, " + std::to_string(int(i.code)) + ", in " + call.handler.name);
        break;
    }
}

void Interpreter::callByName(Call &call, const std::string &name) {
    const bool wanted = call.wantsResult;
    std::vector<Value> arguments = std::exchange(call.arguments, {});
    if (name == "return") {
        call.result = arguments.empty() ? Value() : std::move(arguments[0]);
        return;
    }
    Value result;
    const auto instance = arguments.empty() ? nullptr : arguments[0].object<Instance>();
    const Handler *method = instance ? instance->script.handler(name) : nullptr;
    const MovieScripts::Found found = method || !_scripts ? MovieScripts::Found() : _scripts->find(name);
    if (method)
        result = execute(instance->script, *method, instance, std::move(arguments));
    else if (found.handler)
        result = execute(found.from, *found.handler, nullptr, std::move(arguments));
    else if (!callBuiltIn(*this, name, arguments, result) && !_host.call(name, arguments, result))
        fail(name + " isn't known, in " + call.handler.name);
    if (wanted)
        call.push(std::move(result));
}

void Interpreter::getNumbered(Call &call, int kind) {
    const size_t above = kind == kOfPlayer ? 1 : kind == kOfMember ? 3 : 2;
    if (!call.has(above))
        return fail("a script is damaged, in " + call.handler.name);
    const int number = call.pop().number();
    const std::string property = propertyName(kind, number);
    Value of;
    if (kind == kOfMember) {
        std::vector<Value> named(2);
        named[1] = call.pop();
        named[0] = call.pop();
        if (named[1].number() == 0) // no cast is said
            named.pop_back();
        if (property == "number") {
            // Asked for one that isn't there too.
            Value found;
            _host.call("the number of member", named, found);
            call.push(std::move(found));
            return;
        }
        _host.call("member", named, of);
    } else if (kind != kOfPlayer) {
        of = SpriteRef{call.pop().number()};
    }
    Value value;
    if (!ending() && (property.empty() || !_host.get(of, property, value)))
        fail("a property isn't known, " + std::to_string(kind) + ":" + std::to_string(number) + ", in " +
             call.handler.name);
    call.push(std::move(value));
}

void Interpreter::setNumbered(Call &call, int kind) {
    const size_t above = kind == kOfPlayer ? 2 : kind == kOfMember ? 4 : 3;
    if (!call.has(above))
        return fail("a script is damaged, in " + call.handler.name);
    const int number = call.pop().number();
    const Value value = call.pop();
    const std::string property = propertyName(kind, number);
    Value of;
    if (kind == kOfMember) {
        std::vector<Value> named(2);
        named[1] = call.pop();
        named[0] = call.pop();
        if (named[1].number() == 0)
            named.pop_back();
        _host.call("member", named, of);
    } else if (kind != kOfPlayer) {
        of = SpriteRef{call.pop().number()};
    }
    if (!ending() && (property.empty() || !_host.set(of, property, value)))
        fail("a property isn't known, " + std::to_string(kind) + ":" + std::to_string(number) + ", in " +
             call.handler.name);
}

void Interpreter::deleteFrom(Call &call, int kind) {
    const int place = call.pop().number() / kPlaceScale;
    const ChunkExpression what = popChunk(call.stack);
    if (kind != kVariableParameter || place < 0 || size_t(place) >= call.parameters.size())
        return fail("delete isn't done yet from what " + call.handler.name + " asks");
    Value &variable = call.parameters[size_t(place)];
    variable = deleteChunk(variable.text(), what);
}

} // namespace reluva::director
