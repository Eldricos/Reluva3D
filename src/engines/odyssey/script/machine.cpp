// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/script/machine.h"

#include "engines/odyssey/formats/gff.h"

#include <cstdio>
#include <cstdlib>
#include <utility>

namespace reluva::odyssey {

namespace {

// OBJECT_SELF's and OBJECT_INVALID's constants (ncs.md, the constants).
constexpr int32_t kSelfConstant = 0;
constexpr int32_t kInvalidConstant = 1;

constexpr uint8_t kIntInt = 0x20;
constexpr uint8_t kFloatFloat = 0x21;
constexpr uint8_t kObjectObject = 0x22;
constexpr uint8_t kStringString = 0x23;
constexpr uint8_t kIntFloat = 0x25;
constexpr uint8_t kFloatInt = 0x26;
constexpr uint8_t kEnginesFirst = 0x30;
constexpr uint8_t kEnginesLast = 0x39;
constexpr uint8_t kVectorVector = 0x3a;
constexpr uint8_t kVectorFloat = 0x3b;
constexpr uint8_t kFloatVector = 0x3c;

bool isNumber(uint8_t type) {
    return type == ncs_type::kInt || type == ncs_type::kObject;
}

bool isEngine(uint8_t type) {
    return type >= ncs_type::kEngineFirst && type < ncs_type::kEngineFirst + 4;
}

ScriptValue emptyOf(uint8_t type) {
    ScriptValue v;
    v.type = type;
    if (type == ncs_type::kObject)
        v.integer = int32_t(kInvalidObject);
    return v;
}

bool sameValue(const ScriptValue &a, const ScriptValue &b) {
    if (a.type != b.type)
        return false;
    switch (a.type) {
    case ncs_type::kFloat:
        return a.real == b.real;
    case ncs_type::kString:
        return a.text == b.text;
    case ncs_type::kInt:
    case ncs_type::kObject:
        return a.integer == b.integer;
    default:
        if (!a.engine || !b.engine)
            return !a.engine && !b.engine;
        return a.engine->equals(*b.engine);
    }
}

// A declared type's stack type; 0 for void, kVectorType for a vector,
// kActionType for an action, which isn't on the stack.
constexpr uint8_t kVectorType = 0xf0;
constexpr uint8_t kActionType = 0xf1;
constexpr uint8_t kUnknownType = 0xf2;

uint8_t stackTypeOf(const std::string &declared) {
    if (declared == "int")
        return ncs_type::kInt;
    if (declared == "float")
        return ncs_type::kFloat;
    if (declared == "string")
        return ncs_type::kString;
    if (declared == "object")
        return ncs_type::kObject;
    if (declared == "effect")
        return ncs_type::kEngineFirst + 0;
    if (declared == "event")
        return ncs_type::kEngineFirst + 1;
    if (declared == "location")
        return ncs_type::kEngineFirst + 2;
    if (declared == "talent")
        return ncs_type::kEngineFirst + 3;
    if (declared == "vector")
        return kVectorType;
    if (declared == "action")
        return kActionType;
    if (declared == "void")
        return 0;
    return kUnknownType;
}

} // namespace

ScriptValue ScriptValue::ofInt(int32_t v) {
    ScriptValue s;
    s.integer = v;
    return s;
}

ScriptValue ScriptValue::ofFloat(float v) {
    ScriptValue s;
    s.type = ncs_type::kFloat;
    s.real = v;
    return s;
}

ScriptValue ScriptValue::ofString(std::string v) {
    ScriptValue s;
    s.type = ncs_type::kString;
    s.text = std::move(v);
    return s;
}

ScriptValue ScriptValue::ofObject(ObjectId v) {
    ScriptValue s;
    s.type = ncs_type::kObject;
    s.integer = int32_t(v);
    return s;
}

ScriptValue ScriptValue::ofEngine(int structure, std::shared_ptr<const EngineValue> v) {
    ScriptValue s;
    s.type = uint8_t(ncs_type::kEngineFirst + structure);
    s.engine = std::move(v);
    return s;
}

int32_t ScriptCall::intArgument(size_t i) const {
    return i < arguments.size() ? arguments[i].value.integer : 0;
}

float ScriptCall::floatArgument(size_t i) const {
    return i < arguments.size() ? arguments[i].value.real : 0.0f;
}

const std::string &ScriptCall::stringArgument(size_t i) const {
    static const std::string kNone;
    return i < arguments.size() ? arguments[i].value.text : kNone;
}

ObjectId ScriptCall::objectArgument(size_t i) const {
    return i < arguments.size() ? ObjectId(arguments[i].value.integer) : kInvalidObject;
}

std::array<float, 3> ScriptCall::vectorArgument(size_t i) const {
    return i < arguments.size() ? arguments[i].vector : std::array<float, 3>{};
}

const std::shared_ptr<const EngineValue> &ScriptCall::engineArgument(size_t i) const {
    static const std::shared_ptr<const EngineValue> kNone;
    return i < arguments.size() ? arguments[i].value.engine : kNone;
}

void ScriptCall::returnInt(int32_t v) {
    result = Argument{ScriptValue::ofInt(v), {}};
}

void ScriptCall::returnFloat(float v) {
    result = Argument{ScriptValue::ofFloat(v), {}};
}

void ScriptCall::returnString(std::string v) {
    result = Argument{ScriptValue::ofString(std::move(v)), {}};
}

void ScriptCall::returnObject(ObjectId v) {
    result = Argument{ScriptValue::ofObject(v), {}};
}

void ScriptCall::returnVector(std::array<float, 3> v) {
    result = Argument{{}, v};
}

void ScriptCall::returnEngine(std::shared_ptr<const EngineValue> v) {
    ScriptValue s;
    s.engine = std::move(v);
    result = Argument{std::move(s), {}};
}

void ScriptCall::abort(std::string why) {
    aborted = std::move(why);
}

struct ScriptMachine::Run {
    std::shared_ptr<const NCSScript> script;
    std::string name;
    ObjectId self = kInvalidObject;
    std::vector<ScriptValue> stack;
    int32_t bp = 0;
    std::vector<size_t> returns; // the instructions JSR goes back to
    size_t pc = 0;
    std::optional<ScriptSituation> held; // the last STORE_STATE's
    std::string error;
    size_t count = 0;

    bool fail(const std::string &why) {
        const NCSInstruction &in = script->instructions()[pc];
        char at[16];
        std::snprintf(at, sizeof at, "%08x", in.at);
        error = name + ": " + ncsOpName(in.op) + " at " + at + ": " + why;
        return false;
    }

    // An element by a byte offset from SP or BP, which must lie on the stack.
    bool element(int64_t from, int32_t offset, int64_t &index) {
        if (offset % 4)
            return fail("offset " + std::to_string(offset) + " isn't a multiple of 4");
        index = from + offset / 4;
        if (index < 0 || index >= int64_t(stack.size()))
            return fail("offset " + std::to_string(offset) + " is off the stack");
        return true;
    }

    bool elements(int32_t bytes, size_t &n) {
        if (bytes < 0 || bytes % 4)
            return fail("size " + std::to_string(bytes) + " isn't a multiple of 4");
        n = size_t(bytes / 4);
        return true;
    }

    bool pop(ScriptValue &out, uint8_t type) {
        if (stack.empty())
            return fail("the stack is empty");
        if (stack.back().type != type)
            return fail("found type " + std::to_string(stack.back().type) + " where " + std::to_string(type) +
                        " was wanted");
        out = std::move(stack.back());
        stack.pop_back();
        return true;
    }

    bool popInt(int32_t &v) {
        ScriptValue s;
        if (!pop(s, ncs_type::kInt))
            return false;
        v = s.integer;
        return true;
    }

    bool popFloat(float &v) {
        ScriptValue s;
        if (!pop(s, ncs_type::kFloat))
            return false;
        v = s.real;
        return true;
    }

    bool popVector(std::array<float, 3> &v) { return popFloat(v[2]) && popFloat(v[1]) && popFloat(v[0]); }

    void pushVector(const std::array<float, 3> &v) {
        for (const float f : v)
            stack.push_back(ScriptValue::ofFloat(f));
    }
};

ScriptMachine::ScriptMachine(const NWScript &routines, ScriptHost &host) : _routines(routines), _host(host) {
}

ScriptMachine::Result ScriptMachine::run(std::shared_ptr<const NCSScript> script, const std::string &name,
                                         ObjectId self) {
    Run r;
    r.script = std::move(script);
    r.name = name;
    r.self = self;
    return execute(r);
}

ScriptMachine::Result ScriptMachine::resume(const ScriptSituation &situation) {
    Run r;
    r.script = situation.script;
    r.name = situation.name;
    r.self = situation.self;
    r.stack = situation.stack;
    r.bp = situation.basePointer;
    Result result;
    const int index = r.script ? r.script->indexAt(situation.resumeAt) : -1;
    if (index < 0) {
        result.error = situation.name + ": no instruction where the held code goes on";
        return result;
    }
    r.pc = size_t(index);
    return execute(r);
}

namespace {

int32_t wrapped(int64_t v) {
    return int32_t(uint32_t(uint64_t(v)));
}

} // namespace

ScriptMachine::Result ScriptMachine::execute(Run &r) {
    Result result;
    const auto stop = [&] {
        result.error = r.error;
        result.instructions = r.count;
        return result;
    };
    if (!r.script || r.script->instructions().empty()) {
        result.error = r.name + ": no code";
        return result;
    }
    const std::vector<NCSInstruction> &code = r.script->instructions();
    for (;;) {
        if (r.pc >= code.size()) {
            r.error = r.name + ": ran past its last instruction";
            return stop();
        }
        if (r.count == _limit) {
            r.fail("past " + std::to_string(_limit) + " instructions");
            return stop();
        }
        ++r.count;
        const NCSInstruction &in = code[r.pc];
        size_t next = r.pc + 1;
        bool ok = true;
        switch (in.op) {
        case NCSOp::kReserve:
            if (in.type == ncs_type::kInt || in.type == ncs_type::kFloat || in.type == ncs_type::kString ||
                in.type == ncs_type::kObject || isEngine(in.type))
                r.stack.push_back(emptyOf(in.type));
            else
                ok = r.fail("no value of type " + std::to_string(in.type));
            break;
        case NCSOp::kConst:
            if (in.type == ncs_type::kInt)
                r.stack.push_back(ScriptValue::ofInt(in.value));
            else if (in.type == ncs_type::kFloat)
                r.stack.push_back(ScriptValue::ofFloat(in.real));
            else if (in.type == ncs_type::kString)
                r.stack.push_back(ScriptValue::ofString(in.text));
            else
                r.stack.push_back(ScriptValue::ofObject(in.value == kSelfConstant      ? r.self
                                                        : in.value == kInvalidConstant ? kInvalidObject
                                                                                       : ObjectId(in.value)));
            break;
        case NCSOp::kCopyDownSP:
        case NCSOp::kCopyDownBP: {
            size_t n = 0;
            int64_t to = 0;
            const int64_t from = in.op == NCSOp::kCopyDownSP ? int64_t(r.stack.size()) : r.bp;
            if (!(ok = r.elements(in.count, n) && r.element(from, in.value, to)))
                break;
            if (n > r.stack.size() || to + int64_t(n) > int64_t(r.stack.size())) {
                ok = r.fail("copies past the stack");
                break;
            }
            const std::vector<ScriptValue> top(r.stack.end() - int64_t(n), r.stack.end());
            for (size_t i = 0; i < n; ++i)
                r.stack[size_t(to) + i] = top[i];
            break;
        }
        case NCSOp::kCopyTopSP:
        case NCSOp::kCopyTopBP: {
            size_t n = 0;
            int64_t at = 0;
            const int64_t from = in.op == NCSOp::kCopyTopSP ? int64_t(r.stack.size()) : r.bp;
            if (!(ok = r.elements(in.count, n) && r.element(from, in.value, at)))
                break;
            if (at + int64_t(n) > int64_t(r.stack.size())) {
                ok = r.fail("copies past the stack");
                break;
            }
            for (size_t i = 0; i < n; ++i)
                r.stack.push_back(r.stack[size_t(at) + i]);
            break;
        }
        case NCSOp::kMoveSP: {
            size_t n = 0;
            if (!(ok = r.elements(-in.value, n)))
                break;
            if (n > r.stack.size())
                ok = r.fail("takes off more than the stack holds");
            else
                r.stack.resize(r.stack.size() - n);
            break;
        }
        case NCSOp::kDestruct: {
            size_t total = 0;
            size_t keepAt = 0;
            size_t keep = 0;
            if (!(ok = r.elements(in.value, total) && r.elements(in.count, keepAt) && r.elements(in.kept, keep)))
                break;
            if (total > r.stack.size() || keepAt + keep > total) {
                ok = r.fail("removes more than the stack holds");
                break;
            }
            const size_t base = r.stack.size() - total;
            std::vector<ScriptValue> kept(r.stack.begin() + int64_t(base + keepAt),
                                          r.stack.begin() + int64_t(base + keepAt + keep));
            r.stack.resize(base);
            for (ScriptValue &v : kept)
                r.stack.push_back(std::move(v));
            break;
        }
        case NCSOp::kDecrementSP:
        case NCSOp::kIncrementSP:
        case NCSOp::kDecrementBP:
        case NCSOp::kIncrementBP: {
            int64_t at = 0;
            const bool sp = in.op == NCSOp::kDecrementSP || in.op == NCSOp::kIncrementSP;
            if (!(ok = r.element(sp ? int64_t(r.stack.size()) : r.bp, in.value, at)))
                break;
            ScriptValue &v = r.stack[size_t(at)];
            if (v.type != ncs_type::kInt) {
                ok = r.fail("isn't an int");
                break;
            }
            const bool down = in.op == NCSOp::kDecrementSP || in.op == NCSOp::kDecrementBP;
            v.integer = wrapped(int64_t(v.integer) + (down ? -1 : 1));
            break;
        }
        case NCSOp::kSaveBP: {
            const int32_t old = r.bp;
            r.bp = int32_t(r.stack.size());
            r.stack.push_back(ScriptValue::ofInt(old));
            break;
        }
        case NCSOp::kRestoreBP: {
            int32_t old = 0;
            if ((ok = r.popInt(old)))
                r.bp = old;
            break;
        }
        case NCSOp::kJump:
        case NCSOp::kJumpSubroutine:
        case NCSOp::kJumpIfZero:
        case NCSOp::kJumpIfNotZero: {
            bool take = true;
            if (in.op == NCSOp::kJumpIfZero || in.op == NCSOp::kJumpIfNotZero) {
                int32_t v = 0;
                if (!(ok = r.popInt(v)))
                    break;
                take = (v == 0) == (in.op == NCSOp::kJumpIfZero);
            }
            if (in.op == NCSOp::kJumpSubroutine)
                r.returns.push_back(next);
            if (take)
                next = size_t(r.script->indexAt(uint32_t(int64_t(in.at) + in.value)));
            break;
        }
        case NCSOp::kReturn:
            if (r.returns.empty()) {
                result.finished = true;
                result.instructions = r.count;
                if (!r.stack.empty() && r.stack.front().type == ncs_type::kInt)
                    result.value = r.stack.front().integer;
                return result;
            }
            next = r.returns.back();
            r.returns.pop_back();
            break;
        case NCSOp::kStoreState: {
            size_t globals = 0;
            size_t locals = 0;
            if (!(ok = r.elements(in.value, globals) && r.elements(in.count, locals)))
                break;
            if (globals > size_t(r.bp) || size_t(r.bp) > r.stack.size() || locals > r.stack.size()) {
                ok = r.fail("holds more than the stack has");
                break;
            }
            ScriptSituation s;
            s.name = r.name;
            s.script = r.script;
            s.self = r.self;
            // The code to hold is `type` bytes on, past the JMP after this (ncs.md).
            s.resumeAt = in.at + in.type;
            s.basePointer = int32_t(globals);
            s.stack.assign(r.stack.begin() + (r.bp - int64_t(globals)), r.stack.begin() + r.bp);
            s.stack.insert(s.stack.end(), r.stack.end() - int64_t(locals), r.stack.end());
            r.held = std::move(s);
            break;
        }
        case NCSOp::kAction: {
            const NWScriptRoutine *routine = _routines.routine(size_t(in.value));
            if (!routine) {
                ok = r.fail("routine " + std::to_string(in.value) + " isn't declared");
                break;
            }
            ScriptCall call;
            call.routine = uint16_t(in.value);
            call.declaration = routine;
            call.self = r.self;
            const size_t given = size_t(in.count);
            // The first argument is on top.
            for (size_t i = 0; i < given && ok; ++i) {
                ScriptCall::Argument a;
                const uint8_t type =
                    i < routine->parameters.size() ? stackTypeOf(routine->parameters[i].type) : kUnknownType;
                if (type == kActionType) {
                    if (!r.held) {
                        ok = r.fail("an action argument with no code held");
                        break;
                    }
                    call.action = std::move(r.held);
                    r.held.reset();
                } else if (type == kVectorType) {
                    if (r.stack.size() < 3) {
                        ok = r.fail("the stack is empty");
                        break;
                    }
                    // A vector is pushed x first, so its z is on top.
                    a.vector = {r.stack[r.stack.size() - 3].real, r.stack[r.stack.size() - 2].real,
                                r.stack.back().real};
                    r.stack.resize(r.stack.size() - 3);
                } else if (type == kUnknownType) {
                    if (r.stack.empty()) {
                        ok = r.fail("the stack is empty");
                        break;
                    }
                    a.value = std::move(r.stack.back());
                    r.stack.pop_back();
                } else if (!r.stack.empty() && isNumber(type) && isNumber(r.stack.back().type)) {
                    // An int where an object should be, or the other way,
                    // as scripts compiled against an older list give
                    // (ncs.md): passed on as the routine's type, its
                    // number kept (guessed: whether the program checks
                    // isn't traced).
                    a.value = std::move(r.stack.back());
                    a.value.type = type;
                    r.stack.pop_back();
                } else {
                    ok = r.pop(a.value, type);
                }
                call.arguments.push_back(std::move(a));
            }
            if (!ok)
                break;
            for (size_t i = given; i < routine->parameters.size(); ++i) {
                ScriptCall::Argument a;
                // One left out with no default, as 12 calls to
                // AddPartyMember leave one (ncs.md), is its type's empty
                // value (guessed: what the program's routine reads then
                // isn't traced).
                if (!defaultArgument(routine->parameters[i], r.self, a, &_routines)) {
                    const uint8_t type = stackTypeOf(routine->parameters[i].type);
                    if (type != kVectorType)
                        a.value = emptyOf(type == kActionType || type == kUnknownType ? ncs_type::kInt : type);
                }
                call.arguments.push_back(std::move(a));
            }
            _host.callRoutine(call);
            if (!call.aborted.empty()) {
                ok = r.fail(routine->name + ": " + call.aborted);
                break;
            }
            const uint8_t type = stackTypeOf(routine->returnType);
            if (type == kVectorType) {
                r.pushVector(call.result ? call.result->vector : std::array<float, 3>{});
            } else if (type != 0 && type != kActionType && type != kUnknownType) {
                ScriptValue v = call.result ? std::move(call.result->value) : emptyOf(type);
                v.type = type;
                r.stack.push_back(std::move(v));
            }
            break;
        }
        case NCSOp::kNot:
        case NCSOp::kComplement: {
            int32_t v = 0;
            if ((ok = r.popInt(v)))
                r.stack.push_back(ScriptValue::ofInt(in.op == NCSOp::kNot ? int32_t(v == 0) : ~v));
            break;
        }
        case NCSOp::kNegate:
            if (in.type == ncs_type::kFloat) {
                float v = 0;
                if ((ok = r.popFloat(v)))
                    r.stack.push_back(ScriptValue::ofFloat(-v));
            } else {
                int32_t v = 0;
                if ((ok = r.popInt(v)))
                    r.stack.push_back(ScriptValue::ofInt(wrapped(-int64_t(v))));
            }
            break;
        case NCSOp::kEqual:
        case NCSOp::kNotEqual: {
            bool same = false;
            if (in.type == ncs_type::kStructures) {
                size_t n = 0;
                if (!(ok = r.elements(in.count, n)))
                    break;
                if (2 * n > r.stack.size()) {
                    ok = r.fail("compares more than the stack holds");
                    break;
                }
                const size_t b = r.stack.size() - n;
                const size_t a = b - n;
                same = true;
                for (size_t i = 0; i < n; ++i)
                    same = same && sameValue(r.stack[a + i], r.stack[b + i]);
                r.stack.resize(a);
            } else {
                uint8_t type = 0;
                if (in.type == kIntInt)
                    type = ncs_type::kInt;
                else if (in.type == kFloatFloat)
                    type = ncs_type::kFloat;
                else if (in.type == kObjectObject)
                    type = ncs_type::kObject;
                else if (in.type == kStringString)
                    type = ncs_type::kString;
                else if (in.type >= kEnginesFirst && in.type <= kEnginesLast)
                    type = uint8_t(ncs_type::kEngineFirst + (in.type - kEnginesFirst));
                ScriptValue a;
                ScriptValue b;
                if (!type) {
                    ok = r.fail("can't compare type " + std::to_string(in.type));
                    break;
                }
                if (!(ok = r.pop(b, type) && r.pop(a, type)))
                    break;
                same = sameValue(a, b);
            }
            r.stack.push_back(ScriptValue::ofInt(int32_t(same == (in.op == NCSOp::kEqual))));
            break;
        }
        case NCSOp::kLogicalAnd:
        case NCSOp::kLogicalOr:
        case NCSOp::kInclusiveOr:
        case NCSOp::kExclusiveOr:
        case NCSOp::kBitwiseAnd:
        case NCSOp::kShiftLeft:
        case NCSOp::kShiftRight:
        case NCSOp::kUnsignedShiftRight:
        case NCSOp::kModulus: {
            int32_t a = 0;
            int32_t b = 0;
            if (!(ok = r.popInt(b) && r.popInt(a)))
                break;
            int32_t v = 0;
            switch (in.op) {
            case NCSOp::kLogicalAnd:
                v = a && b;
                break;
            case NCSOp::kLogicalOr:
                v = a || b;
                break;
            case NCSOp::kInclusiveOr:
                v = a | b;
                break;
            case NCSOp::kExclusiveOr:
                v = a ^ b;
                break;
            case NCSOp::kBitwiseAnd:
                v = a & b;
                break;
            // Shifts by their count's low five bits, as an x86 shift takes it (guessed).
            case NCSOp::kShiftLeft:
                v = int32_t(uint32_t(a) << (b & 31));
                break;
            case NCSOp::kShiftRight:
                v = a >> (b & 31);
                break;
            case NCSOp::kUnsignedShiftRight:
                v = int32_t(uint32_t(a) >> (b & 31));
                break;
            default:
                if (b == 0) {
                    ok = r.fail("modulus by zero");
                    break;
                }
                v = b == -1 ? 0 : a % b;
                break;
            }
            if (ok)
                r.stack.push_back(ScriptValue::ofInt(v));
            break;
        }
        case NCSOp::kGreaterOrEqual:
        case NCSOp::kGreater:
        case NCSOp::kLess:
        case NCSOp::kLessOrEqual:
        case NCSOp::kAdd:
        case NCSOp::kSubtract:
        case NCSOp::kMultiply:
        case NCSOp::kDivide: {
            const bool comparison = in.op == NCSOp::kGreaterOrEqual || in.op == NCSOp::kGreater ||
                                    in.op == NCSOp::kLess || in.op == NCSOp::kLessOrEqual;
            if (in.type == kStringString && in.op == NCSOp::kAdd) {
                ScriptValue a;
                ScriptValue b;
                if ((ok = r.pop(b, ncs_type::kString) && r.pop(a, ncs_type::kString)))
                    r.stack.push_back(ScriptValue::ofString(a.text + b.text));
                break;
            }
            if (in.type == kVectorVector || in.type == kVectorFloat || in.type == kFloatVector) {
                std::array<float, 3> a{};
                std::array<float, 3> b{};
                float f = 0;
                const bool sum = in.op == NCSOp::kAdd || in.op == NCSOp::kSubtract;
                if (in.type == kVectorVector && sum) {
                    if ((ok = r.popVector(b) && r.popVector(a)))
                        for (size_t k = 0; k < 3; ++k)
                            a[k] = in.op == NCSOp::kAdd ? a[k] + b[k] : a[k] - b[k];
                } else if (in.type == kVectorFloat && !sum && !comparison) {
                    if ((ok = r.popFloat(f) && r.popVector(a)))
                        for (float &k : a)
                            k = in.op == NCSOp::kMultiply ? k * f : k / f;
                } else if (in.type == kFloatVector && in.op == NCSOp::kMultiply) {
                    if ((ok = r.popVector(a) && r.popFloat(f)))
                        for (float &k : a)
                            k *= f;
                } else {
                    ok = r.fail("no such vector operation");
                }
                if (ok)
                    r.pushVector(a);
                break;
            }
            if (in.type == kIntInt) {
                int32_t a = 0;
                int32_t b = 0;
                if (!(ok = r.popInt(b) && r.popInt(a)))
                    break;
                int32_t v = 0;
                switch (in.op) {
                case NCSOp::kGreaterOrEqual:
                    v = a >= b;
                    break;
                case NCSOp::kGreater:
                    v = a > b;
                    break;
                case NCSOp::kLess:
                    v = a < b;
                    break;
                case NCSOp::kLessOrEqual:
                    v = a <= b;
                    break;
                case NCSOp::kAdd:
                    v = wrapped(int64_t(a) + b);
                    break;
                case NCSOp::kSubtract:
                    v = wrapped(int64_t(a) - b);
                    break;
                case NCSOp::kMultiply:
                    v = wrapped(int64_t(a) * b);
                    break;
                default:
                    if (b == 0) {
                        ok = r.fail("division by zero");
                        break;
                    }
                    v = b == -1 ? wrapped(-int64_t(a)) : a / b;
                    break;
                }
                if (ok)
                    r.stack.push_back(ScriptValue::ofInt(v));
                break;
            }
            if (in.type == kFloatFloat || in.type == kIntFloat || in.type == kFloatInt) {
                float a = 0;
                float b = 0;
                if (in.type == kFloatInt) {
                    int32_t i = 0;
                    ok = r.popInt(i) && r.popFloat(a);
                    b = float(i);
                } else if (in.type == kIntFloat) {
                    int32_t i = 0;
                    ok = r.popFloat(b) && r.popInt(i);
                    a = float(i);
                } else {
                    ok = r.popFloat(b) && r.popFloat(a);
                }
                if (!ok)
                    break;
                if (comparison) {
                    const bool v = in.op == NCSOp::kGreaterOrEqual ? a >= b
                                   : in.op == NCSOp::kGreater      ? a > b
                                   : in.op == NCSOp::kLess         ? a < b
                                                                   : a <= b;
                    r.stack.push_back(ScriptValue::ofInt(int32_t(v)));
                } else {
                    const float v = in.op == NCSOp::kAdd        ? a + b
                                    : in.op == NCSOp::kSubtract ? a - b
                                    : in.op == NCSOp::kMultiply ? a * b
                                                                : a / b;
                    r.stack.push_back(ScriptValue::ofFloat(v));
                }
                break;
            }
            ok = r.fail("no such operation on type " + std::to_string(in.type));
            break;
        }
        case NCSOp::kStoreStateAll:
        case NCSOp::kNoOp:
            // Never used by the game's scripts (ncs.md), so what they do is unknown.
            ok = r.fail("isn't known to be used, so isn't run");
            break;
        }
        if (!ok)
            return stop();
        r.pc = next;
    }
}

bool defaultArgument(const NWScriptParameter &parameter, ObjectId self, ScriptCall::Argument &out,
                     const NWScript *constants) {
    std::string text = parameter.defaultValue;
    if (text.empty())
        return false;
    const uint8_t type = stackTypeOf(parameter.type);
    if (constants)
        for (const NWScriptConstant &c : constants->constants())
            if (c.name == text) {
                text = c.value;
                break;
            }
    if (type == kVectorType) {
        // As [x,y,z].
        if (text.size() < 2 || text.front() != '[' || text.back() != ']')
            return false;
        std::array<float, 3> v{};
        const char *p = text.c_str() + 1;
        for (size_t k = 0; k < 3; ++k) {
            char *end = nullptr;
            v[k] = std::strtof(p, &end);
            if (end == p)
                return false;
            p = end;
            while (*p == ',' || *p == ' ')
                ++p;
        }
        out.vector = v;
        return true;
    }
    if (type == ncs_type::kObject) {
        if (text == "OBJECT_SELF")
            out.value = ScriptValue::ofObject(self);
        else if (text == "OBJECT_INVALID")
            out.value = ScriptValue::ofObject(kInvalidObject);
        else
            return false;
        return true;
    }
    if (type == ncs_type::kString) {
        if (text.size() < 2 || text.front() != '"' || text.back() != '"')
            return false;
        out.value = ScriptValue::ofString(text.substr(1, text.size() - 2));
        return true;
    }
    char *end = nullptr;
    if (type == ncs_type::kFloat) {
        const float f = std::strtof(text.c_str(), &end);
        if (end == text.c_str())
            return false;
        out.value = ScriptValue::ofFloat(f);
        return true;
    }
    if (type == ncs_type::kInt) {
        const long v = std::strtol(text.c_str(), &end, 0);
        if (end == text.c_str() || *end)
            return false;
        out.value = ScriptValue::ofInt(int32_t(v));
        return true;
    }
    // An engine structure's default is empty.
    if (isEngine(type)) {
        out.value = emptyOf(type);
        return true;
    }
    return false;
}

namespace {

constexpr int kSituationStruct = 0;

} // namespace

void saveSituation(const ScriptSituation &s, GFFStruct &out, const EngineValueSaver *engines) {
    // As the program writes it: the code, a CRC it leaves 0, the pointers,
    // the name, then the stack (0x5d1440).
    const std::vector<uint8_t> code = s.script ? s.script->bytes() : std::vector<uint8_t>{};
    out.addInt("CodeSize", int32_t(code.size()));
    if (!code.empty())
        out.addData("Code", code);
    out.addDword("CRC", 0);
    out.addInt("InstructionPtr", int32_t(s.resumeAt));
    out.addInt("SecondaryPtr", s.secondary);
    out.addString("Name", s.name);
    out.addInt("StackSize", int32_t(s.stack.size() * 4));
    GFFStruct &stack = out.addStruct("Stack", kSituationStruct);
    // Elements, as the stack's pointers count (0x5ceb90).
    stack.addInt("BasePointer", s.basePointer);
    stack.addInt("StackPointer", int32_t(s.stack.size()));
    stack.addInt("TotalSize", int32_t(s.stack.size()));
    std::vector<GFFStruct> &list = stack.addList("Stack");
    for (const ScriptValue &v : s.stack) {
        GFFStruct &e = list.emplace_back(kSituationStruct);
        e.addChar("Type", int8_t(v.type));
        switch (v.type) {
        case ncs_type::kInt:
            e.addInt("Value", v.integer);
            break;
        case ncs_type::kFloat:
            e.addFloat("Value", v.real);
            break;
        case ncs_type::kString:
            e.addString("Value", v.text);
            break;
        case ncs_type::kObject:
            e.addDword("Value", uint32_t(v.integer));
            break;
        default:
            if (engines && isEngine(v.type))
                engines->save(v.type - ncs_type::kEngineFirst, v.engine.get(), e);
            break;
        }
    }
}

Error loadSituation(const GFFStruct &in, ScriptSituation &out, const EngineValueSaver *engines,
                    const std::function<std::shared_ptr<const NCSScript>(const std::string &)> &loadScript) {
    ScriptSituation s;
    s.name = in.getString("Name");
    const std::vector<uint8_t> *code = in.getData("Code");
    if (in.getInt("CodeSize") > 0 && code) {
        auto script = std::make_shared<NCSScript>();
        if (Error err = script->parse(*code))
            return Error::fail("held code of " + s.name + ": " + err.message);
        s.script = std::move(script);
    } else if (loadScript) {
        s.script = loadScript(s.name);
    }
    if (!s.script)
        return Error::fail("held code of " + s.name + ": no code saved, and no script of that name");
    s.resumeAt = uint32_t(in.getInt("InstructionPtr"));
    s.secondary = int32_t(in.getInt("SecondaryPtr"));
    const GFFStruct *stack = in.getStruct("Stack");
    if (!stack)
        return Error::fail("held code of " + s.name + ": no Stack");
    s.basePointer = int32_t(stack->getInt("BasePointer"));
    const int64_t used = stack->getInt("StackPointer");
    const std::vector<GFFStruct> &list = stack->getList("Stack");
    if (used < 0 || size_t(used) > list.size())
        return Error::fail("held code of " + s.name + ": its stack holds fewer elements than it says");
    for (int64_t i = 0; i < used; ++i) {
        const GFFStruct &e = list[size_t(i)];
        ScriptValue v;
        v.type = uint8_t(e.getInt("Type"));
        switch (v.type) {
        case ncs_type::kInt:
            v.integer = int32_t(e.getInt("Value"));
            break;
        case ncs_type::kFloat:
            v.real = e.getFloat("Value");
            break;
        case ncs_type::kString:
            v.text = e.getString("Value");
            break;
        case ncs_type::kObject:
            v.integer = int32_t(uint32_t(e.getInt("Value")));
            break;
        default:
            if (!isEngine(v.type))
                return Error::fail("held code of " + s.name + ": an element of type " + std::to_string(v.type));
            if (engines)
                v.engine = engines->load(v.type - ncs_type::kEngineFirst, e);
            break;
        }
        s.stack.push_back(std::move(v));
    }
    if (s.basePointer < 0 || size_t(s.basePointer) > s.stack.size())
        return Error::fail("held code of " + s.name + ": its base pointer is off its stack");
    out = std::move(s);
    return Error::success();
}

} // namespace reluva::odyssey
