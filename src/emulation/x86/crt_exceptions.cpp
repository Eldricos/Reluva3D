// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/crt_exceptions.h"

#include <algorithm>
#include <array>
#include <utility>

namespace reluva::x86 {

namespace {

constexpr uint32_t kChainEnd = 0xffffffffu;
constexpr uint32_t kSearch = 1;            // EXCEPTION_DISPOSITION's
constexpr uint32_t kUnwinding = 0x2 | 0x4; // EXCEPTION_RECORD's flags: to a frame, or of the whole stack
constexpr uint32_t kNoLevel = 0xffffffffu;

// A C++ exception's record: its code, and its first parameter, which says
// how its tables are laid out.
constexpr uint32_t kCppException = 0xe06d7363;
constexpr uint32_t kCppLayout = 0x19930520;
constexpr uint32_t kLastCppLayout = 0x19930522;

// A frame of __try blocks is {next, handler, table, level, EBP}, with the
// EXCEPTION_POINTERS just below and ESP below that. Its table has, for each
// level, {the level around it, filter, block}; without a filter, the block
// is a __finally.
constexpr uint32_t kTryTable = 8;
constexpr uint32_t kTryLevel = 12;
constexpr uint32_t kTryEbp = 16;
constexpr uint32_t kTryEntry = 12;

// A C++ function's is {next, handler, state, EBP}, ESP below it.
constexpr uint32_t kCppState = 8;
constexpr uint32_t kCppEbp = 12;

// FuncInfo: layout, how many states, their unwinding, how many try blocks,
// them, and (not used here) more.
constexpr uint32_t kInfoStates = 4;
constexpr uint32_t kInfoUnwind = 8;
constexpr uint32_t kInfoTries = 12;
constexpr uint32_t kInfoTryBlocks = 16;
constexpr uint32_t kInfoFlags = 32; // the last layout's: 1, catch (...) is for C++ exceptions alone
// A try block: its first and last states, its catch blocks' last, how many
// they are, and them.
constexpr uint32_t kTryBlockSize = 20;
// A catch block: its type's qualities, the type (0: ...), where its object
// is from EBP, its code.
constexpr uint32_t kCatchSize = 16;
constexpr uint32_t kByReference = 0x8;
constexpr uint32_t kCppAlone = 0x40; // a catch (...) not for Windows' exceptions
// A type an object can be caught as: its qualities, the type, where it is
// in the object (three words), its size, its copy constructor.
constexpr uint32_t kSimpleType = 0x1;
constexpr uint32_t kReferenceOnly = 0x2;
constexpr uint32_t kVirtualBases = 0x4;

// jmp_buf's words, after EBP, EBX, EDI, ESI, ESP and EIP (setjmp.h's
// _JUMP_BUFFER).
constexpr uint32_t kJumpFrame = 24;
constexpr uint32_t kJumpLevel = 28;
constexpr uint32_t kJumpCookie = 32;
constexpr uint32_t kJumpUnwind = 36;
constexpr uint32_t kJumpData = 40;
constexpr uint32_t kJumpKept = 0x56433230; // the words from here on are filled

bool unwinding(const Cpu &c, uint32_t record) {
    return (c.read32(record + 4) & kUnwinding) != 0;
}

bool isCpp(const Cpu &c, uint32_t record) {
    const uint32_t layout = c.read32(record + 20);
    return c.read32(record) == kCppException && c.read32(record + 16) >= 3 && layout >= kCppLayout &&
           layout <= kLastCppLayout;
}

// Where the part of an object a type is of begins (the CatchableType's
// three words: how far on; a virtual base's table, or -1, and its place
// there).
uint32_t partOf(const Cpu &c, uint32_t object, uint32_t type) {
    uint32_t at = object + c.read32(type + 8);
    if (const uint32_t table = c.read32(type + 12); int32_t(table) >= 0)
        at += table + c.read32(c.read32(object + table) + c.read32(type + 16));
    return at;
}

} // namespace

// A block of a function's (a filter, a __finally, a destructor's call),
// which finds its variables by EBP.
void CrtExceptions::callBlock(uint32_t block, uint32_t ebp) {
    const std::array<uint32_t, 8> kept = c.reg;
    c.reg[Cpu::EBP] = ebp;
    uint32_t result = 0;
    if (Error e = c.call(block, {}, result))
        c.abort(e.message);
    c.reg = kept;
    c.reg[Cpu::EAX] = result;
}

void CrtExceptions::addOwn() {
    if (_catchGuard)
        return;
    // On the chain while a catch block runs: it answers for the try blocks
    // in it, and an exception leaving it is the end of the one it handled.
    _catchGuard = c.addNative(s.dll + "!exception in a catch block", [this](Cpu &cpu) {
        const uint32_t record = cpu.arg(0);
        const uint32_t guard = cpu.arg(1);
        const std::vector<Handled> &all = _threads[cpu.fsBase].handled;
        const auto it = std::find_if(all.begin(), all.end(), [&](const Handled &h) { return h.guard == guard; });
        if (it != all.end()) {
            const Handled in = *it;
            if (unwinding(cpu, record)) {
                unwindObjects(in.frame, in.table, in.first);
                leaveCatch(record);
            } else {
                findCatch({record, in.frame, cpu.arg(2), in.table, guard, int32_t(in.first), int32_t(in.last)});
            }
        }
        cpu.reg[Cpu::EAX] = kSearch;
        return 0u;
    });
    // A catch block returns here, with where its function goes on.
    _catchEnd = c.addNative(s.dll + "!catch block done", [this](Cpu &cpu) {
        const uint32_t next = cpu.reg[Cpu::EAX];
        if (_threads[cpu.fsBase].handled.empty()) {
            cpu.abort("a catch block ended with none running");
            return 0u;
        }
        const Handled handled = _threads[cpu.fsBase].handled.back();
        cpu.write32(cpu.fsBase, cpu.read32(handled.guard));
        leaveCatch(0);
        cpu.reg[Cpu::EBP] = handled.frame + kCppEbp;
        cpu.reg[Cpu::ESP] = handled.stack - 4;
        cpu.write32(cpu.reg[Cpu::ESP], next); // returned to
        return 0u;
    });
    // On the chain while a __finally block runs, for _abnormal_termination.
    _finallyGuard = c.addNative(s.dll + "!exception in __finally", [](Cpu &cpu) {
        cpu.reg[Cpu::EAX] = kSearch;
        return 0u;
    });
}

// C's __try.

// Runs the __finally blocks from the frame's level out to `level`.
void CrtExceptions::unwindTries(uint32_t frame, uint32_t level) {
    addOwn();
    const std::array<uint32_t, 8> kept = c.reg;
    const uint32_t chain = c.read32(c.fsBase);
    const uint32_t guard = c.reg[Cpu::ESP] - 8;
    c.reg[Cpu::ESP] = guard;
    while (true) {
        const uint32_t at = c.read32(frame + kTryLevel);
        if (at == kNoLevel || at == level)
            break;
        const uint32_t entry = c.read32(frame + kTryTable) + kTryEntry * at;
        if (!c.valid(entry, kTryEntry)) {
            c.abort("a __try block's table is outside memory");
            break;
        }
        // First, so an exception in the block doesn't run it again.
        c.write32(frame + kTryLevel, c.read32(entry));
        if (c.read32(entry + 4))
            continue;
        c.write32(guard, chain);
        c.write32(guard + 4, _finallyGuard);
        c.write32(c.fsBase, guard);
        callBlock(c.read32(entry + 8), frame + kTryEbp);
        c.write32(c.fsBase, chain);
    }
    c.reg = kept;
}

uint32_t CrtExceptions::structuredHandler(uint32_t record, uint32_t frame, uint32_t context) {
    if (unwinding(c, record)) {
        unwindTries(frame, kNoLevel);
        return kSearch;
    }
    c.reg[Cpu::ESP] -= 8;
    const uint32_t pointers = c.reg[Cpu::ESP];
    c.write32(pointers, record);
    c.write32(pointers + 4, context);
    c.write32(frame - 4, pointers); // for GetExceptionInformation
    for (uint32_t level = c.read32(frame + kTryLevel); level != kNoLevel;) {
        const uint32_t entry = c.read32(frame + kTryTable) + kTryEntry * level;
        if (!c.valid(entry, kTryEntry)) {
            c.abort("a __try block's table is outside memory");
            break;
        }
        const uint32_t around = c.read32(entry);
        if (const uint32_t filter = c.read32(entry + 4)) {
            callBlock(filter, frame + kTryEbp);
            const int32_t answer = int32_t(c.reg[Cpu::EAX]);
            if (answer < 0) {
                c.reg[Cpu::ESP] += 8;
                return 0; // ExceptionContinueExecution
            }
            if (answer > 0) {
                p.unwindTo(frame, record);
                unwindTries(frame, level);
                c.write32(frame + kTryLevel, around);
                // To the __except block, which takes ESP from the frame.
                c.reg[Cpu::EBP] = frame + kTryEbp;
                c.reg[Cpu::ESP] -= 4;
                c.write32(c.reg[Cpu::ESP], c.read32(entry + 8));
                c.leaveTo(frame);
                return kSearch;
            }
        }
        level = around;
    }
    c.reg[Cpu::ESP] += 8;
    return kSearch;
}

// C++.

bool CrtExceptions::uncaught() const {
    const auto thread = _threads.find(c.fsBase);
    return thread != _threads.end() && thread->second.thrown > 0;
}

void CrtExceptions::terminate(const std::string &why) {
    uint32_t result = 0;
    if (terminateHandler)
        if (Error e = c.call(terminateHandler, {}, result))
            c.abort(e.message);
    c.abort(why);
}

void CrtExceptions::throwObject(uint32_t object, uint32_t info, uint32_t popBytes, uint32_t below) {
    ++_threads[c.fsBase].thrown;
    Cpu::Context at = c.context();
    at.eip = c.read32(c.reg[Cpu::ESP]);
    if (below)
        at.reg[Cpu::ESP] -= below;
    else
        at.reg[Cpu::ESP] += 4 + popBytes;
    const Win32Process::Exception e{kCppException, 1, {kCppLayout, object, info}, {}};
    std::string why;
    if (!p.raiseException(e, at, why))
        terminate(why);
}

// Runs the destructors from the frame's state back to `state`.
void CrtExceptions::unwindObjects(uint32_t frame, uint32_t info, uint32_t state) {
    while (true) {
        // A state is always numbered after the one around it.
        const uint32_t at = c.read32(frame + kCppState);
        if (int32_t(at) <= int32_t(state))
            return;
        const uint32_t entry = c.read32(info + kInfoUnwind) + 8 * at;
        if (at >= c.read32(info + kInfoStates) || !c.valid(entry, 8)) {
            c.abort("a C++ function's state isn't in its table");
            return;
        }
        // First, so an exception in the destructor doesn't run it again.
        c.write32(frame + kCppState, c.read32(entry));
        if (const uint32_t action = c.read32(entry + 4))
            callBlock(action, frame + kCppEbp);
    }
}

// The type a catch block takes an object as, of those it can be caught as.
std::optional<uint32_t> CrtExceptions::matching(uint32_t throwInfo, uint32_t handler) const {
    constexpr uint32_t kQualifiers = 0x1 | 0x2; // const, volatile
    const uint32_t wanted = c.read32(handler + 4);
    const uint32_t qualities = c.read32(handler);
    const uint32_t types = c.read32(throwInfo + 12);
    const uint32_t count = std::min(c.read32(types), 0x1000u);
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t type = c.read32(types + 4 + 4 * i);
        const uint32_t descriptor = c.read32(type + 4);
        // One class's descriptors differ between modules; their names don't.
        if (descriptor != wanted && c.string(descriptor + 8) != c.string(wanted + 8))
            continue;
        if ((c.read32(type) & kReferenceOnly) && !(qualities & kByReference))
            continue;
        if (c.read32(throwInfo) & kQualifiers & ~qualities)
            continue;
        return type;
    }
    return std::nullopt;
}

// Gives a catch block its variable.
void CrtExceptions::copyObject(uint32_t object, uint32_t type, uint32_t handler, uint32_t ebp) {
    const uint32_t offset = c.read32(handler + 8);
    if (!type || !offset)
        return;
    const uint32_t to = ebp + offset;
    const uint32_t size = c.read32(type + 20);
    const uint32_t constructor = c.read32(type + 24);
    const uint32_t part = partOf(c, object, type);
    if (c.read32(handler) & kByReference) {
        c.write32(to, part);
    } else if (c.read32(type) & kSimpleType) {
        for (uint32_t i = 0; i < size; ++i)
            c.write8(to + i, c.read8(object + i));
        // A pointer: to the base it's caught as a pointer to.
        if (const uint32_t pointer = c.read32(to); size == 4 && pointer)
            c.write32(to, partOf(c, pointer, type));
    } else if (constructor) {
        const std::array<uint32_t, 8> kept = c.reg;
        c.reg[Cpu::ECX] = to;
        std::vector<uint32_t> args{part};
        if (c.read32(type) & kVirtualBases)
            args.push_back(1); // it's to make them
        uint32_t result = 0;
        if (Error e = c.call(constructor, args, result))
            c.abort(e.message);
        c.reg = kept;
    } else {
        for (uint32_t i = 0; i < size; ++i)
            c.write8(to + i, c.read8(part + i));
    }
}

// The innermost catch block of the thread's is over: by an exception going
// past it (its record), or at its end (0). Its object is destroyed, unless
// it's what's going past, or a block further out still has it.
void CrtExceptions::leaveCatch(uint32_t passing) {
    std::vector<Handled> &all = _threads[c.fsBase].handled;
    if (all.empty())
        return;
    const Handled done = all.back();
    all.pop_back();
    c.write32(done.frame - 4, done.stack);
    if (!done.object || (passing && isCpp(c, passing) && c.read32(passing + 24) == done.object))
        return;
    if (std::any_of(all.begin(), all.end(), [&](const Handled &h) { return h.object == done.object; }))
        return;
    const uint32_t destructor = c.read32(done.info + 4);
    if (!destructor)
        return;
    const std::array<uint32_t, 8> kept = c.reg;
    c.reg[Cpu::ECX] = done.object;
    uint32_t result = 0;
    if (Error e = c.call(destructor, {}, result))
        c.abort(e.message);
    c.reg = kept;
}

void CrtExceptions::enterCatch(const Asked &asked, uint32_t tryBlock, uint32_t handler, uint32_t type) {
    addOwn();
    const uint32_t record = asked.record;
    const uint32_t frame = asked.frame;
    Handled handled;
    handled.frame = frame;
    handled.record = record;
    handled.table = asked.table;
    handled.first = c.read32(tryBlock + 4) + 1;
    handled.last = c.read32(tryBlock + 8);
    const bool cpp = isCpp(c, record);
    if (cpp) {
        handled.object = c.read32(record + 24);
        handled.info = c.read32(record + 28);
        copyObject(handled.object, type, handler, frame + kCppEbp);
    }
    p.unwindTo(asked.chain, record);
    c.write32(record + 4, c.read32(record + 4) & ~kUnwinding); // it may be thrown again
    unwindObjects(frame, asked.table, c.read32(tryBlock));
    c.write32(frame + kCppState, handled.first);
    handled.stack = c.read32(frame - 4);

    // The block runs below the stack of what threw, where the object is.
    c.reg[Cpu::ESP] -= 8;
    handled.guard = c.reg[Cpu::ESP];
    c.write32(handled.guard, asked.chain);
    c.write32(handled.guard + 4, _catchGuard);
    c.write32(c.fsBase, handled.guard);
    Thread &thread = _threads[c.fsBase];
    thread.handled.push_back(handled);
    if (cpp)
        thread.thrown = std::max(thread.thrown - 1, 0);
    c.reg[Cpu::EBP] = frame + kCppEbp;
    c.reg[Cpu::ESP] -= 8;
    c.write32(c.reg[Cpu::ESP], c.read32(handler + 12));
    c.write32(c.reg[Cpu::ESP] + 4, _catchEnd);
    c.leaveTo(asked.chain);
}

uint32_t CrtExceptions::cppHandler(uint32_t record, uint32_t frame, uint32_t context, uint32_t info) {
    const uint32_t layout = c.read32(info) & 0x1fffffff; // the rest are flags of later compilers'
    if (layout < kCppLayout || layout > kLastCppLayout) {
        c.abort("a C++ function's exception table isn't laid out in a way known here");
        return kSearch;
    }
    if (unwinding(c, record)) {
        unwindObjects(frame, info, kNoLevel);
        return kSearch;
    }
    findCatch({record, frame, context, info, frame, 0, INT32_MAX});
    return kSearch;
}

// Goes to the catch block that takes the exception, if one does: at the
// native's return, by the stack as this leaves it.
void CrtExceptions::findCatch(Asked asked) {
    const int32_t state = int32_t(c.read32(asked.frame + kCppState));
    std::vector<uint32_t> tryBlocks; // those the function is in, the innermost first
    for (uint32_t i = 0; i < c.read32(asked.table + kInfoTries); ++i) {
        const uint32_t tryBlock = c.read32(asked.table + kInfoTryBlocks) + kTryBlockSize * i;
        if (!c.valid(tryBlock, kTryBlockSize)) {
            c.abort("a C++ function's try blocks are outside memory");
            return;
        }
        const int32_t low = int32_t(c.read32(tryBlock));
        const int32_t high = int32_t(c.read32(tryBlock + 4));
        if (state >= low && state <= high && low >= asked.first && high <= asked.last)
            tryBlocks.push_back(tryBlock);
    }
    if (tryBlocks.empty())
        return;
    uint32_t &record = asked.record;
    if (isCpp(c, record) && !c.read32(record + 28)) { // throw;
        const Thread &thread = _threads[c.fsBase];
        if (thread.handled.empty()) {
            terminate("the program threw a C++ exception again (throw;) with none being handled");
            return;
        }
        record = thread.handled.back().record;
    }
    const bool cpp = isCpp(c, record);
    if (const uint32_t translator = _threads[c.fsBase].translator; !cpp && translator) {
        // It throws a C++ exception in place of this one, or returns.
        const std::array<uint32_t, 8> kept = c.reg;
        c.reg[Cpu::ESP] -= 8;
        const uint32_t pointers = c.reg[Cpu::ESP];
        c.write32(pointers, record);
        c.write32(pointers + 4, asked.context);
        uint32_t result = 0;
        if (Error e = c.call(translator, {c.read32(record), pointers}, result))
            c.abort(e.message);
        c.reg = kept;
    }
    const bool cppAlone =
        (c.read32(asked.table) & 0x1fffffff) == kLastCppLayout && (c.read32(asked.table + kInfoFlags) & 1);
    for (const uint32_t tryBlock : tryBlocks) {
        for (uint32_t i = 0; i < c.read32(tryBlock + 12); ++i) {
            const uint32_t handler = c.read32(tryBlock + 16) + kCatchSize * i;
            const uint32_t type = c.read32(handler + 4);
            const bool any = !type || !c.read8(type + 8);
            if (any && (cpp || !(cppAlone || (c.read32(handler) & kCppAlone))))
                return enterCatch(asked, tryBlock, handler, 0);
            if (any || !cpp)
                continue;
            if (const auto match = matching(c.read32(record + 28), handler))
                return enterCatch(asked, tryBlock, handler, *match);
        }
    }
}

// setjmp and longjmp.

// _setjmp(buffer), or _setjmp3(buffer, how many more, what unwinds the
// function, its level, more for that).
uint32_t CrtExceptions::keepJump(bool extended) {
    const uint32_t to = c.arg(0);
    const uint32_t frame = c.read32(c.fsBase);
    const uint32_t more = extended ? c.arg(1) : 0;
    const uint32_t kept[8] = {
        c.reg[Cpu::EBP], c.reg[Cpu::EBX],
        c.reg[Cpu::EDI], c.reg[Cpu::ESI],
        c.reg[Cpu::ESP], c.read32(c.reg[Cpu::ESP]),
        frame,           more >= 2 ? c.arg(3) : frame == kChainEnd ? kNoLevel : c.read32(frame + kTryLevel)};
    for (uint32_t i = 0; i < 8; ++i)
        c.write32(to + 4 * i, kept[i]);
    if (!extended)
        return 0; // an older jmp_buf ends here
    c.write32(to + kJumpCookie, kJumpKept);
    c.write32(to + kJumpUnwind, more ? c.arg(2) : 0);
    for (uint32_t i = 2; i < std::min(more, 8u); ++i)
        c.write32(to + kJumpData + 4 * (i - 2), c.arg(int(2 + i)));
    return 0;
}

void CrtExceptions::jump() {
    const uint32_t from = c.arg(0);
    const uint32_t value = c.arg(1);
    const uint32_t frame = c.read32(from + kJumpFrame);
    if (c.read32(c.fsBase) != frame)
        p.unwindTo(frame, 0);
    const bool extended = c.read32(from + kJumpCookie) == kJumpKept;
    if (const uint32_t unwind = extended && frame != kChainEnd ? c.read32(from + kJumpUnwind) : 0) {
        uint32_t result = 0;
        if (Error e = c.call(unwind, {from}, result))
            c.abort(e.message);
    }
    static constexpr Cpu::Reg kOrder[] = {Cpu::EBP, Cpu::EBX, Cpu::EDI, Cpu::ESI, Cpu::ESP};
    for (uint32_t i = 0; i < 5; ++i)
        c.reg[kOrder[i]] = c.read32(from + 4 * i);
    const uint32_t stack = c.reg[Cpu::ESP];
    c.write32(stack, c.read32(from + 20)); // returned to, as from setjmp
    c.reg[Cpu::EAX] = value ? value : 1;
    c.leaveTo(stack);
}

void CrtExceptions::addMore(const std::function<void(const std::string &name, Cpu::Native fn)> &provide) {
    provide("_setjmp", [this](Cpu &cpu) {
        cpu.reg[Cpu::EAX] = keepJump(false);
        return 0u;
    });
    provide("_setjmp3", [this](Cpu &cpu) {
        cpu.reg[Cpu::EAX] = keepJump(true);
        return 0u;
    });
    provide("longjmp", [this](Cpu &) {
        jump();
        return 0u;
    });
    // What _setjmp3 is given to unwind a function by: a C++ one's table is
    // the first of the words after.
    provide("__CxxLongjmpUnwind", [this](Cpu &cpu) {
        const uint32_t from = cpu.arg(0);
        unwindObjects(cpu.read32(from + kJumpFrame), cpu.read32(from + kJumpData), cpu.read32(from + kJumpLevel));
        return 4u;
    });
    provide("_seh_longjmp_unwind", [this](Cpu &cpu) {
        const uint32_t from = cpu.arg(0);
        unwindTries(cpu.read32(from + kJumpFrame), cpu.read32(from + kJumpLevel));
        return 4u;
    });
    provide("_local_unwind2", [this](Cpu &cpu) {
        unwindTries(cpu.arg(0), cpu.arg(1));
        return 0u;
    });
    provide("_global_unwind2", [this](Cpu &cpu) {
        const uint32_t frame = cpu.arg(0);
        p.unwindTo(frame, 0);
        cpu.leaveTo(frame);
        return 0u;
    });
    provide("_abnormal_termination", [this](Cpu &cpu) {
        const uint32_t handler = cpu.read32(cpu.read32(cpu.fsBase) + 4);
        cpu.reg[Cpu::EAX] = _finallyGuard && handler == _finallyGuard ? 1 : 0;
        return 0u;
    });
    provide("?_set_se_translator@@YAP6AXIPAU_EXCEPTION_POINTERS@@@ZP6AXI0@Z@Z", [this](Cpu &cpu) {
        cpu.reg[Cpu::EAX] = std::exchange(_threads[cpu.fsBase].translator, cpu.arg(0));
        return 0u;
    });
    provide("?set_terminate@@YAP6AXXZP6AXXZ@Z", [this](Cpu &cpu) {
        cpu.reg[Cpu::EAX] = std::exchange(terminateHandler, cpu.arg(0));
        return 0u;
    });
}

} // namespace reluva::x86
