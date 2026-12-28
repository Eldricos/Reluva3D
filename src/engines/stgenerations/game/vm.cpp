// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stgenerations/game/vm.h"

#include <algorithm>

#include "engines/stgenerations/debug.h"
#include "engines/stgenerations/formats/opcodes.h"
#include "engines/stgenerations/game/savedvalue.h"

namespace reluva::stgenerations {

namespace {

// Handler key, as built by the original's registration method (0x455F28).
uint16_t handlerKey(uint16_t event, int16_t state) {
    return (uint16_t)(((event & 0xFF) << 8) | ((uint16_t)state & 0xFF));
}

// Guards against runaway scripts; real blocks are a few hundred instructions at most.
const uint32_t kMaxInstructionsPerBlock = 100000;
// Guards against events that keep triggering state changes.
const int kMaxEventDepth = 64;

} // namespace

ScriptVM::ScriptVM(const ScriptFile &script, ScriptHost *host) : _script(script), _host(host) {
    reset();
}

void ScriptVM::reset() {
    _instances.clear();
    _instances.resize(_script.getObjects().size());
    for (size_t i = 0; i < _instances.size(); i++) {
        ScriptInstance &instance = _instances[i];
        instance.object = &_script.getObjects()[i];
        for (const ScriptState &state : instance.object->states) {
            for (const ScriptBlock &block : state.blocks)
                instance.handlers[handlerKey(block.event, state.id)] = &block;
        }
    }
    _globals.assign(kGlobalCount, 0);
    _stack.clear();
}

int ScriptVM::findInstance(uint16_t id) const {
    for (size_t i = 0; i < _instances.size(); i++) {
        if (_instances[i].object->id == id)
            return (int)i;
    }
    return -1;
}

void ScriptVM::sync(Serializer &s) {
    s.syncCount((uint32_t)_instances.size());
    for (ScriptInstance &instance : _instances) {
        if (s.err())
            return;
        s.syncAsSint16(instance.state);
        s.syncAsBool(instance.enabled);
        s.syncAsSint16(instance.pendingState);
        s.syncVector(instance.locals, [](Serializer &ser, int16_t &v) { ser.syncAsSint16(v); });
        int32_t parent = -1;
        if (instance.parent)
            parent = (int32_t)(instance.parent - _instances.data());
        syncRange(s, parent, -1, (int32_t)_instances.size() - 1);
        if (s.isLoading())
            instance.parent = parent >= 0 ? &_instances[parent] : nullptr;
    }
    // An event looks for its handler from parent to parent: they must not go round.
    for (const ScriptInstance &instance : _instances) {
        size_t parents = 0;
        for (const ScriptInstance *p = instance.parent; p && s.isLoading(); p = p->parent) {
            if (++parents > _instances.size()) {
                s.fail();
                return;
            }
        }
    }
    // Globals: only the ones set.
    uint32_t count = 0;
    if (s.isSaving()) {
        for (int16_t v : _globals)
            count += v != 0;
    }
    s.syncAsUint32(count);
    if (s.isLoading())
        std::fill(_globals.begin(), _globals.end(), 0);
    int index = 0;
    for (uint32_t i = 0; i < count && !s.err(); i++) {
        if (s.isSaving()) {
            while (_globals[index] == 0)
                index++;
        }
        uint16_t at = (uint16_t)index;
        s.syncAsUint16(at);
        int16_t value = s.isSaving() ? _globals[index] : 0;
        s.syncAsSint16(value);
        if (s.isLoading() && at < _globals.size())
            _globals[at] = value;
        index++;
    }
}

int16_t ScriptVM::getGlobal(int index) const {
    return index >= 0 && index < kGlobalCount ? _globals[index] : 0;
}

void ScriptVM::setGlobal(int index, int16_t value) {
    if (index >= 0 && index < kGlobalCount)
        _globals[index] = value;
    else
        log::warning("Script: global %d out of range", index);
}

void ScriptVM::push(int16_t value) {
    if (_stack.size() >= kMaxStack) {
        log::warning("Script: stack overflow");
        return;
    }
    _stack.push_back(value);
}

int16_t ScriptVM::pop() {
    if (_stack.empty()) {
        log::warning("Script: stack underflow");
        return 0;
    }
    int16_t value = _stack.back();
    _stack.pop_back();
    return value;
}

uint16_t ScriptVM::word(uint32_t ip) const {
    const std::vector<uint16_t> &code = _script.getCode();
    return ip < code.size() ? code[ip] : (uint16_t)kOpEnd;
}

int16_t ScriptVM::sendEvent(ScriptInstance &self, uint16_t event, const std::vector<int16_t> &args) {
    if (!self.enabled)
        return 0;
    if (_depth >= kMaxEventDepth) {
        log::warning("Script: event %u to object %u nested too deeply", event, self.object->id);
        return 0;
    }

    if (self.state != -1) {
        for (ScriptInstance *owner = &self; owner; owner = owner->parent) {
            auto it = owner->handlers.find(handlerKey(event, self.state));
            if (it == owner->handlers.end())
                continue;

            const ScriptBlock *block = it->second;
            _depth++;
            int16_t result = execute(self, block->codeStart, args);
            if (self.pendingState != -1) {
                int16_t state = self.pendingState;
                self.pendingState = -1;
                setState(self, state);
            } else if (block->nextState != -1) {
                setState(self, block->nextState);
            }
            _depth--;
            return result;
        }
    }

    if (_host)
        _host->unhandledEvent(*this, self, event, args);
    return 0;
}

void ScriptVM::setState(ScriptInstance &self, int16_t state) {
    if (self.state == state)
        return;
    sendEvent(self, kEventLeaveState);
    self.state = state;
    sendEvent(self, kEventEnterState);
}

uint32_t ScriptVM::skipConditional(uint32_t ip) const {
    int depth = 1;
    while (true) {
        uint16_t op = word(ip);
        if (op >= kOpIfEq && op <= kOpIfLe) {
            depth++;
            ip++;
        } else if (op == kOpEndif) {
            ip++;
            if (--depth <= 0)
                return ip;
        } else if (op == kOpElse) {
            ip++;
            if (depth <= 1)
                return ip;
        } else if (op == kOpEnd) {
            return ip;
        } else {
            ip += getInstructionLength(op);
        }
    }
}

void ScriptVM::callNative(ScriptInstance &self, uint16_t op) {
    if (_host) {
        _host->callNative(*this, self, op);
        return;
    }

    // No host: keep the stack balanced so execution can continue.
    const OpcodeInfo *info = getOpcodeInfo(op);
    if (_stubbed.insert(op).second)
        debugC(1, "scripts", "Script: opcode %02x (%s) not implemented", op, info ? info->name : "?");
    if (info) {
        for (int i = 0; i < info->pops; i++)
            pop();
        for (int i = 0; i < info->pushes; i++)
            push(0);
    }
}

int16_t ScriptVM::execute(ScriptInstance &self, uint32_t ip, const std::vector<int16_t> &args) {
    // Each block runs on a fresh stack, with the event arguments pushed last
    // to first so the first argument is on top.
    std::vector<int16_t> savedStack;
    savedStack.swap(_stack);
    for (size_t i = args.size(); i-- > 0;)
        push(args[i]);

    int16_t result = 0;
    uint32_t executed = 0;
    bool running = true;

    while (running) {
        if (++executed > kMaxInstructionsPerBlock) {
            log::warning("Script: object %u ran too long", self.object->id);
            break;
        }
        _instructionCount++;

        uint16_t op = word(ip++);
        switch (op) {
        case kOpEnd:
            running = false;
            break;
        case kOpNop:
        case kOpEndif:
            break;
        case kOpPush:
            push((int16_t)word(ip++));
            break;
        case kOpPop:
            pop();
            break;
        case kOpPushSelf:
            push((int16_t)self.object->id);
            break;
        case kOpPushBlock:
            for (int i = 0; i < 7; i++)
                push((int16_t)word(ip++));
            break;
        case kOpPush32:
            push((int16_t)word(ip++));
            push((int16_t)word(ip++));
            break;
        case kOpSetResult:
            result = pop();
            break;
        case kOpGotoState:
            self.pendingState = pop();
            break;
        case kOpCase: {
            int16_t c = pop();
            int16_t b = pop();
            int16_t a = pop();
            push(a);
            if (a == c) {
                self.pendingState = b;
                running = false;
            }
            break;
        }
        case kOpIfEq:
        case kOpIfNe:
        case kOpIfGt:
        case kOpIfGe:
        case kOpIfLt:
        case kOpIfLe: {
            int16_t b = pop();
            int16_t a = pop();
            push(a);
            bool pass = op == kOpIfEq   ? a == b
                        : op == kOpIfNe ? a != b
                        : op == kOpIfGt ? a > b
                        : op == kOpIfGe ? a >= b
                        : op == kOpIfLt ? a < b
                                        : a <= b;
            if (!pass)
                ip = skipConditional(ip);
            break;
        }
        case kOpElse:
            ip = skipConditional(ip);
            break;
        case kOpReturn:
            running = false;
            break;
        case kOpAllocLocals: {
            int16_t count = pop();
            if (count > 0 && (size_t)count > self.locals.size())
                self.locals.resize(count, 0);
            break;
        }
        case kOpGetLocal: {
            int16_t index = pop();
            push(index >= 0 && (size_t)index < self.locals.size() ? self.locals[index] : 0);
            break;
        }
        case kOpSetLocal: {
            int16_t index = pop();
            int16_t value = pop();
            if (index >= 0 && (size_t)index < self.locals.size())
                self.locals[index] = value;
            else
                log::warning("Script: object %u local %d out of range", self.object->id, index);
            break;
        }
        case kOpGetGlobal:
            push(getGlobal(pop()));
            break;
        case kOpSetGlobal: {
            int16_t index = pop();
            int16_t value = pop();
            setGlobal(index, value);
            break;
        }
        case kOpInc:
            push((int16_t)(pop() + 1));
            break;
        case kOpDec:
            push((int16_t)(pop() - 1));
            break;
        case kOpAdd:
        case kOpSub:
        case kOpMul:
        case kOpDiv:
        case kOpSignDiff:
        case kOpAnd:
        case kOpOr:
        case kOpXor: {
            // The original computes "top op below".
            int top = pop();
            int below = pop();
            int value = 0;
            switch (op) {
            case kOpAdd:
                value = top + below;
                break;
            case kOpSub:
                value = top - below;
                break;
            case kOpMul:
                value = top * below;
                break;
            case kOpDiv:
                if (below == 0) {
                    log::warning("Script: object %u divides by zero", self.object->id);
                    value = 0;
                } else {
                    value = top / below;
                }
                break;
            case kOpSignDiff:
                value = top > below ? 1 : top < below ? -1 : 0;
                break;
            case kOpAnd:
                value = top & below;
                break;
            case kOpOr:
                value = top | below;
                break;
            default:
                value = top ^ below;
                break;
            }
            push((int16_t)value);
            break;
        }
        case kOpNot:
            push((int16_t)~pop());
            break;
        case kOpHighBits:
            push((int16_t)(pop() & 0xE000));
            break;
        case kOpLowBits:
            push((int16_t)(pop() & 0x1FFF));
            break;
        default:
            if (!getOpcodeInfo(op)) {
                log::warning("Script: object %u has unknown opcode %04x", self.object->id, op);
                running = false;
                break;
            }
            callNative(self, op);
            break;
        }
    }

    _stack.swap(savedStack);
    return result;
}

} // namespace reluva::stgenerations
