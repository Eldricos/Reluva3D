// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/script/machine.h"

#include "engines/gamepp/formats/script_libraries.h"

#include "common/log.h"
#include "common/text.h"

#include <algorithm>
#include <cmath>
#include <functional>

namespace reluva::gamepp {

namespace {

constexpr uint32_t kMostLines = 0x4000;   // in one run (0x6bf910)
constexpr int kDeepestCall = 32;          // messages calling messages
constexpr size_t kMostStrings = 1u << 22; // far past what the game makes
constexpr size_t kScratch = 1024;
constexpr size_t kPartWords = 3;
constexpr size_t kMostParts = 16;
constexpr uint32_t kIndexGiven = 0x8000; // an array's index is a number in the line, not a variable
constexpr uint32_t kIndexMask = 0xfff;

// The commands of library 0x3b (0x5c5210), the net's doing the same alone.
enum : uint32_t {
    kRunThread = 0x0,
    kStopThread = 0x5,
    kChangeState = 0xa,
    kBootObject = 0xf,
    kBootTemplate = 0x10,
    kBootObjectMessage = 0x11,
    kBootTemplateMessage = 0x12,
    kStopObject = 0x19,
    kStopSelf = 0x1b,
    kEndProcess = 0x1e,
    kBootNetObject = 0x28,
    kBootNetTemplate = 0x29,
    kBootNetObjectMessage = 0x2a,
    kBootNetTemplateMessage = 0x2b,
};
// And of 0x39.
enum : uint32_t {
    kSend = 0x5,
    kSendSelf = 0x7,
    kCall = 0xa,
    kCallSelf = 0xf,
    kSendNet = 0x14,
    kSendNetSelf = 0x19,
};
// And of ObjectID; TemplateID has the first.
constexpr uint32_t kCopy = 0x5;
constexpr uint32_t kFind = 0xa;
constexpr uint32_t kFindMarked = 0xc;
// And of ObjectID's, those of contexts, clocks and sleep.
enum : uint32_t {
    kCreateContext = 0x28,
    kSwitchContext = 0x2d,
    kDeleteContext = 0x32,
    kSetPauseClock = 0x3c,
    kClearPauseClock = 0x41,
    kRemoveFromSave = 0x43,
    kSleep = 0x46,
    kAwaken = 0x4b,
};
// And of System's.
constexpr uint32_t kPauseGame = 0x19;
constexpr uint32_t kResumeGame = 0x1a;

// Whether a line is passed over: a blank one, one switched off, or one a condition above it has taken in.
bool passedOver(const ScriptLine &line) {
    return line.off || line.library == kNoop || line.library == kComment || line.library == kAnd || line.library == kOr;
}

} // namespace

uint32_t *ScriptCall::at(size_t word) {
    return word < words.size() ? machine.part(frame, words.subspan(word)) : machine.scratch();
}

const std::string &ScriptCall::string(size_t word) {
    return machine.string(at(word));
}

const uint32_t *ScriptCall::worked(size_t word) {
    return word < words.size() ? machine.evaluate(frame, words.subspan(word)) : machine.scratch();
}

ScriptCall::Flag ScriptCall::flag(size_t word, const ScriptTemplate &of) const {
    if (word + 1 >= words.size() || (words[word] & 0xfff) != kTemplateFlag)
        return {};
    const std::vector<Script::Name> &names = frame.routine->owner->script().names;
    const uint32_t name = words[word] >> 16;
    const ScriptFlag *f = name < names.size() ? of.flag(names[name].name) : nullptr;
    if (!f)
        return {};
    // The options are counted from 1, none being the first of them too (0x6574e0).
    const uint32_t option = words[word + 1] >> 16;
    return {f->word, f->mask, (option ? option - 1 : 0) << f->shift & f->mask};
}

void addFlag(uint32_t *flags, const ScriptCall::Flag &option) {
    flags[option.word] |= option.mask;
    flags[option.word + 2] = (flags[option.word + 2] & ~option.mask) | option.bits;
}

ScriptMachine::ScriptMachine(ScriptTemplates &templates, uint32_t seed)
    : _templates(templates), _scratch(kScratch), _generator(seed) {
    addOwnCommands();
}

void ScriptMachine::setCommand(uint32_t library, uint32_t command, ScriptCommand does) {
    _commands[{library, command}] = std::move(does);
}

void ScriptMachine::setOperator(uint32_t type, uint32_t which, ScriptOperator does) {
    _operators[{type, which}] = std::move(does);
}

void ScriptMachine::setSystemVariable(uint32_t library, uint32_t member, std::function<uint32_t()> value) {
    _systemVariables[{library, member}] = std::move(value);
}

uint32_t *ScriptMachine::scratch() {
    ScriptValue &v = _scratch[_nextScratch++ % kScratch];
    v = {};
    return v.data();
}

const std::string &ScriptMachine::string(const uint32_t *value) const {
    static const std::string kEmpty;
    return *value && *value <= _strings.size() ? _strings[*value - 1] : kEmpty;
}

void ScriptMachine::setString(uint32_t *value, std::string text) {
    if (!*value || *value > _strings.size()) {
        if (_strings.size() >= kMostStrings) {
            addUnsupported("more strings than there's room for");
            return;
        }
        _strings.emplace_back();
        *value = uint32_t(_strings.size());
    }
    _strings[*value - 1] = std::move(text);
}

ScriptObject &ScriptMachine::boot(const ScriptTemplate &is, uint32_t context, bool shared) {
    auto &objects = shared && _sharing ? _sharedObjects : _objects;
    auto o = std::make_unique<ScriptObject>();
    o->is = &is;
    o->id = (uint32_t(objects.size()) + 1) | (shared && _sharing ? ScriptObject::kShared : 0);
    o->context = context;
    o->data = is.data();
    o->threads.resize(is.threads().size());
    ScriptObject &out = *objects.emplace_back(std::move(o));
    if (is.firstState())
        start(out, *is.firstState());
    return out;
}

ScriptObject *ScriptMachine::object(uint32_t id) {
    const auto &objects = (id & ScriptObject::kShared) ? _sharedObjects : _objects;
    const uint32_t number = id & ~ScriptObject::kShared;
    ScriptObject *o = number && number <= objects.size() ? objects[number - 1].get() : nullptr;
    return o && !o->stopped ? o : nullptr;
}

std::vector<ScriptObject *> ScriptMachine::objects() {
    std::vector<ScriptObject *> out;
    for (const auto *all : {&_objects, &_sharedObjects})
        for (const auto &o : *all)
            if (o && !o->stopped)
                out.push_back(o.get());
    return out;
}

void ScriptMachine::stop(ScriptObject &object) {
    // Its own code may be what's running: it's taken away once nothing is.
    object.stopped = true;
}

void ScriptMachine::stopContext(uint32_t context) {
    for (ScriptObject *o : objects()) {
        uint32_t c = o->context;
        // One can be put within another of its own; then it ends nowhere.
        for (size_t i = 0; c && c != context && i < _contexts.size(); ++i)
            c = _contexts[c];
        if (c == context)
            stop(*o);
    }
}

void ScriptMachine::clearStopped() {
    if (_depth)
        return;
    clearStopped(_objects);
    clearStopped(_sharedObjects);
}

void ScriptMachine::clearStopped(std::vector<std::unique_ptr<ScriptObject>> &objects) {
    for (auto &o : objects)
        if (o && o->stopped)
            o.reset();
}

void ScriptMachine::startSharing(uint32_t seed) {
    // They're numbered from the first again, as on a PC that has had no game.
    for (const auto &o : _sharedObjects)
        if (o)
            stop(*o);
    clearStopped();
    if (!_depth)
        _sharedObjects.clear();
    _shared.seed(seed);
    _sharing = true;
}

uint32_t ScriptMachine::sharedSum() const {
    std::mt19937 next = _shared;
    constexpr uint32_t kMix = 31;
    auto sum = uint32_t(next());
    for (const auto &o : _sharedObjects)
        sum = sum * kMix + (o && !o->stopped ? o->is->id() : 0);
    return sum;
}

void ScriptMachine::giveOrder(const ScriptOrder &order) {
    Waiting sent;
    sent.object = order.object;
    sent.message = order.message;
    for (const ScriptOrder::Value &value : order.values) {
        ScriptValue v{};
        if (value.isText)
            setString(v.data(), value.text);
        else
            std::copy_n(value.words.begin(), std::min<size_t>(value.words.size(), kMostWords), v.begin());
        sent.values.push_back(v);
    }
    _sent.push_back(std::move(sent));
}

ScriptThread *ScriptMachine::threadOf(ScriptObject &object, const std::string &name) {
    const std::vector<std::string> &names = object.is->threads();
    const auto it = std::find(names.begin(), names.end(), name);
    return it != names.end() ? &object.threads[size_t(it - names.begin())] : nullptr;
}

void ScriptMachine::start(ScriptObject &object, const ScriptRoutine &state) {
    ScriptThread &t = *threadOf(object, state.thread);
    t.state = &state;
    t.cursor = {};
    t.running = true;
    ++t.starts;
}

void ScriptMachine::step() {
    _paused = _pausing;
    _inFrame = true;
    const auto stepInFrame = [this] { return int((_held ? _heldSteps : steps()) % kStepsAFrame); };
    if (!stepInFrame() && beforeFrame)
        _held = !beforeFrame();
    const int inFrame = stepInFrame();
    if (!inFrame)
        for (const int32_t e : {kEventUpdate, kEventMove, kEventFire})
            event(e);
    // Those sent while these are given wait for the next step (0x6b8390).
    std::vector<Waiting> sent;
    sent.swap(_sent);
    for (Waiting &m : sent)
        if (_held && (m.object & ScriptObject::kShared)) {
            _sent.push_back(std::move(m));
        } else if (ScriptObject *to = object(m.object)) {
            std::vector<uint32_t *> arguments;
            for (ScriptValue &v : m.values)
                arguments.push_back(v.data());
            call(*to, m.message, arguments);
        }
    for (ScriptObject *o : objects()) {
        // Threads run once a frame, an object's all on the one step.
        if (int((o->id & ~ScriptObject::kShared) % kStepsAFrame) != inFrame || o->asleep || !isRunning(*o))
            continue;
        for (ScriptThread &thread : o->threads) {
            if (!thread.running || thread.cursor.finished || o->stopped)
                continue;
            ScriptFrame frame;
            frame.object = o;
            frame.routine = thread.state;
            frame.thread = &thread;
            run(frame, thread.cursor);
        }
    }
    clearStopped();
    ++(_held ? _heldSteps : _steps[size_t(_paused)]);
    _inFrame = false;
}

void ScriptMachine::draw(float part) {
    _part = part;
    for (const int32_t e : {kEventPreCamera, kEventCamera, kEventDraw, kEventPostCamera})
        event(e);
}

void ScriptMachine::event(int32_t which, const ScriptEventValues &arguments) {
    for (ScriptObject *o : objects())
        for (const ScriptRoutine *routine : o->is->events()) {
            // The drawing is the one that a pause doesn't stop (its type's +0x1d2).
            if (routine->event != which || o->stopped || routine->asleep != o->asleep ||
                (which != kEventDraw && !isRunning(*o)))
                continue;
            ScriptFrame frame;
            frame.object = o;
            frame.routine = routine;
            frame.event = &arguments;
            frame.drawing = which < kEventMouse || which == kEventPostCamera;
            ScriptCursor cursor;
            run(frame, cursor);
        }
    clearStopped();
}

void ScriptMachine::drawingEvent(ScriptObject &object, const std::string &name, int32_t which,
                                 const ScriptEventValues &arguments) {
    for (const ScriptRoutine *routine : object.is->events()) {
        if (routine->event != which || routine->name != name)
            continue;
        ScriptFrame frame;
        frame.object = &object;
        frame.routine = routine;
        frame.event = &arguments;
        frame.drawing = true;
        ScriptCursor cursor;
        run(frame, cursor);
    }
}

bool ScriptMachine::call(ScriptObject &object, const std::string &message, const std::vector<uint32_t *> &arguments) {
    const ScriptRoutine *routine = object.is->message(message);
    if (!routine)
        return false;
    ScriptFrame frame;
    frame.object = &object;
    frame.routine = routine;
    frame.arguments = arguments;
    ScriptCursor cursor;
    run(frame, cursor);
    return true;
}

void ScriptMachine::run(ScriptFrame &frame, ScriptCursor &cursor) {
    if (_depth >= kDeepestCall) {
        addUnsupported("messages calling one another deeper than the program lets them");
        return;
    }
    ++_depth;
    const ScriptObject *const ran = std::exchange(_runs, frame.object);
    cursor.waiting = false;
    for (uint32_t i = 0; i < kMostLines && !cursor.waiting && !cursor.finished && !frame.object->stopped; ++i) {
        if (cursor.line >= frame.routine->lines.size()) {
            cursor.finished = true;
            break;
        }
        const ScriptLine &line = frame.routine->lines[cursor.line];
        if (passedOver(line)) {
            next(frame, cursor);
            continue;
        }
        if (watch)
            watch(frame, cursor.line);
        _isLineInStep = line.inStep;
        runLine(frame, cursor, line);
    }
    _runs = ran;
    --_depth;
}

void ScriptMachine::next(const ScriptFrame &frame, ScriptCursor &cursor) const {
    const std::vector<ScriptLine> &lines = frame.routine->lines;
    do
        ++cursor.line;
    while (cursor.line < lines.size() && passedOver(lines[cursor.line]));
    cursor.came = false;
    cursor.finished = cursor.line >= lines.size();
}

void ScriptMachine::jump(const ScriptFrame &frame, ScriptCursor &cursor, uint32_t line) const {
    cursor.line = line;
    cursor.came = true;
    cursor.finished = line >= frame.routine->lines.size();
}

bool ScriptMachine::condition(ScriptFrame &frame, ScriptCursor &cursor, std::span<const uint32_t> words) {
    bool is = *evaluate(frame, words) != 0;
    // The And and Or lines below, from the first down: neither binds closer.
    const std::vector<ScriptLine> &lines = frame.routine->lines;
    for (uint32_t i = cursor.line + 1; i < lines.size() && passedOver(lines[i]); ++i) {
        const ScriptLine &line = lines[i];
        if (line.off || (line.library != kAnd && line.library != kOr))
            continue;
        if (line.library == kOr && is)
            break;
        if (line.library == kOr || is)
            is = *evaluate(frame, line.words) != 0;
    }
    return is;
}

void ScriptMachine::runLine(ScriptFrame &frame, ScriptCursor &cursor, const ScriptLine &line) {
    const std::span<const uint32_t> w = line.words;
    const uint32_t first = w.empty() ? 0 : w[0];
    const std::span<const uint32_t> afterOne = w.subspan(std::min<size_t>(1, w.size()));
    const std::span<const uint32_t> afterTwo = w.subspan(std::min<size_t>(2, w.size()));
    switch (line.library) {
    case kAssert:
        break;
    case kSet:
        evaluate(frame, w);
        break;
    case kStop:
        cursor.finished = true;
        return;
    case kCallParent:
        // A state has no parent's to call (0x5d4d00).
        if (frame.routine->thread.empty() && frame.routine->inherited) {
            ScriptFrame inner = frame;
            inner.routine = frame.routine->inherited;
            ScriptCursor at;
            run(inner, at);
        }
        break;
    case kWaitForever:
        cursor.waiting = true;
        return;
    case kWait:
        if (cursor.waited++ < int32_t(*evaluate(frame, w))) {
            cursor.waiting = true;
            return;
        }
        cursor.waited = 0;
        break;
    case kWaitIf:
        if (condition(frame, cursor, w)) {
            cursor.waiting = true;
            return;
        }
        break;
    case kElseIf:
        // Come to from the line above, the branch before it was taken.
        if (!cursor.came) {
            jump(frame, cursor, w.size() > 1 ? w[1] : UINT32_MAX);
            return;
        }
        [[fallthrough]];
    case kIf:
        if (!condition(frame, cursor, afterTwo)) {
            jump(frame, cursor, first);
            return;
        }
        break;
    case kWhile:
    case kUntil:
        if (!condition(frame, cursor, afterOne)) {
            jump(frame, cursor, first);
            return;
        }
        break;
    case kElse:
    case kEndWhile:
    case kEndFor:
    case kEndLoop:
        if (!cursor.came) {
            jump(frame, cursor, first);
            return;
        }
        break;
    case kLoopVar:
    case kLoop:
    case kFor:
        loop(frame, cursor, line);
        return;
    case kSwitch:
    case kCase:
    case kCaseRange:
    case kOrCase:
    case kOrCaseRange:
    case kDefaultCase:
        choose(frame, cursor, line);
        return;
    case kMessageArgument:
        runMessage(frame, w);
        break;
    case kRun: {
        // It can change its own thread's state, which then starts at its first line at once.
        const uint32_t starts = frame.thread ? frame.thread->starts : 0;
        runThreads(frame, w);
        if (frame.thread && frame.thread->starts != starts) {
            frame.routine = frame.thread->state;
            return;
        }
        break;
    }
    default:
        if (line.library >= kFirstType && !w.empty()) {
            const auto it = _commands.find({line.library, first});
            if (it != _commands.end()) {
                ScriptCall c(*this, frame, line.library, w);
                it->second(c);
            } else {
                addUnsupported(text::format("command %x/%x", line.library, first));
            }
        }
        break;
    }
    // What a line calls can start its thread again too, or leave it none.
    if (frame.thread && frame.thread->state != frame.routine) {
        frame.routine = frame.thread->state;
        return;
    }
    if (!cursor.finished) // a thread that has just stopped itself (0x5c5420)
        next(frame, cursor);
}

void ScriptMachine::loop(ScriptFrame &frame, ScriptCursor &cursor, const ScriptLine &line) {
    const std::span<const uint32_t> w = line.words;
    const size_t before = 1;
    const size_t least = before + kPartWords * (line.library == kFor ? 4 : line.library == kLoop ? 1 : 2);
    if (w.size() < least) {
        cursor.finished = true;
        return;
    }
    if (line.library == kFor) {
        const auto value = [&](size_t which) { return int32_t(*part(frame, w.subspan(before + kPartWords * which))); };
        uint32_t *counter = part(frame, w.subspan(before));
        if (cursor.came) {
            const int32_t by = value(3);
            const int32_t end = value(2);
            const int32_t now = int32_t(*counter + uint32_t(by));
            *counter = uint32_t(now);
            if (by >= 0 ? now > end : now < end) {
                jump(frame, cursor, w[0]);
                return;
            }
        } else {
            *counter = uint32_t(value(1)); // and always goes round once
        }
        next(frame, cursor);
        return;
    }
    // One with a variable counts in it, and a script ends a loop by setting it (0x5d15d0).
    const bool counted = line.library == kLoopVar;
    uint32_t &round = counted ? *part(frame, w.subspan(before)) : cursor.loops[line.indent % cursor.loops.size()];
    round = cursor.came ? round + 1 : 0;
    if (int32_t(round) >= int32_t(*evaluate(frame, w.subspan(before + (counted ? kPartWords : 0)))))
        jump(frame, cursor, w[0]);
    else
        next(frame, cursor);
}

void ScriptMachine::choose(ScriptFrame &frame, ScriptCursor &cursor, const ScriptLine &line) {
    const std::span<const uint32_t> w = line.words;
    if (w.empty()) {
        cursor.finished = true;
        return;
    }
    if (line.library == kSwitch) {
        cursor.switched = *evaluate(frame, w.subspan(1));
        jump(frame, cursor, w[0] & 0xffff); // the first case; the end's above it
        return;
    }
    const uint32_t body = w[0] & 0xffff;
    // Come to from the line above, the case before it is done.
    if (!cursor.came) {
        jump(frame, cursor, w.size() > 1 ? w[1] & 0xffff : UINT32_MAX);
        return;
    }
    bool is = line.library == kDefaultCase;
    if (!is && w.size() >= 2 + kPartWords) {
        const int32_t value = int32_t(cursor.switched);
        const int32_t a = int32_t(*part(frame, w.subspan(2)));
        const bool range = line.library == kCaseRange || line.library == kOrCaseRange;
        const int32_t b =
            range && w.size() >= 2 + 2 * kPartWords ? int32_t(*part(frame, w.subspan(2 + kPartWords))) : a;
        is = value >= std::min(a, b) && value <= std::max(a, b);
    }
    jump(frame, cursor, is ? body : w[0] >> 16);
    if (is)
        cursor.came = false;
}

std::string ScriptMachine::nameAt(const ScriptFrame &frame, uint32_t index) const {
    const std::vector<Script::Name> &names = frame.routine->owner->script().names;
    return index < names.size() ? names[index].name : std::string();
}

ScriptMachine::Arguments ScriptMachine::argumentsOf(const ScriptFrame &frame, std::span<const uint32_t> words) {
    Arguments out;
    const uint32_t *scratch = _scratch.front().data();
    const uint32_t *scratchEnd = scratch + _scratch.size() * kMostWords;
    for (size_t i = 0; i + kPartWords <= words.size() && out.values.size() < kMostParts; i += kPartWords) {
        uint32_t *value = part(frame, words.subspan(i));
        if (std::less_equal<>()(scratch, value) && std::less<>()(value, scratchEnd)) {
            ScriptValue &kept = out.kept.emplace_back();
            std::copy_n(value, std::min<size_t>(kMostWords, size_t(scratchEnd - value)), kept.begin());
            value = kept.data();
        }
        out.values.push_back(value);
    }
    return out;
}

void ScriptMachine::runMessage(ScriptFrame &frame, std::span<const uint32_t> w) {
    if (w.empty())
        return;
    const uint32_t command = w[0];
    const bool self = command == kSendSelf || command == kCallSelf || command == kSendNetSelf;
    const size_t name = self ? 1 : 1 + kPartWords;
    if (w.size() <= name)
        return;
    ScriptObject *to = self ? frame.object : object(*part(frame, w.subspan(1)));
    if (!to)
        return;
    const std::string message = nameAt(frame, w[name]);
    const Arguments given = argumentsOf(frame, w.subspan(name + 1));
    const std::vector<uint32_t *> &arguments = given.values;
    if (command == kCall || command == kCallSelf) {
        if (!call(*to, message, arguments))
            addUnsupported("message " + message + ", which " + to->is->name() + " hasn't");
        return;
    }
    if (command != kSend && command != kSendSelf && command != kSendNet && command != kSendNetSelf) {
        addUnsupported(text::format("command 39/%x", command));
        return;
    }
    ScriptOrder order{to->id, message, {}};
    for (size_t i = 0; i < arguments.size(); ++i) {
        const std::span<const uint32_t> p = w.subspan(name + 1 + i * kPartWords);
        const uint32_t type = typeOf(frame, p);
        ScriptOrder::Value &v = order.values.emplace_back();
        v.isText = type == kString;
        if (v.isText)
            v.text = string(arguments[i]);
        else
            v.words.assign(arguments[i], arguments[i] + std::min(wordsOf(type), kMostWords));
    }
    // One for an object that only this PC has isn't the others' (0x485ba0).
    const bool isForAll = command == kSendNet || command == kSendNetSelf;
    if (isForAll && _sharing && to->isShared() && sendOrder)
        sendOrder(order);
    else
        giveOrder(order);
}

const ScriptTemplate *ScriptMachine::templateOf(const ScriptFrame &frame, std::span<const uint32_t> w) {
    if (w.empty())
        return nullptr;
    // A TemplateID's value is the template. An ObjectID variable's first, or an
    // array's, says which it's for: the number of one of its script's references.
    if (typeOf(frame, w) == kTemplateID)
        return _templates.find(*part(frame, w));
    const uint32_t kind = w[0] & 0xfff;
    const std::string name = nameAt(frame, w[0] >> 16);
    const auto valueIn = [&name](const auto &all) -> std::optional<uint32_t> {
        for (const auto &v : all)
            if (v && v->data.name == name && v->data.type == kObjectID)
                return v->value;
        return std::nullopt;
    };
    for (const ScriptTemplate *t = frame.object->is; t; t = t->parent()) {
        const std::optional<uint32_t> value = kind == kVariable ? valueIn(t->script().variables)
                                              : kind == kArray  ? valueIn(t->script().arrays)
                                                                : std::nullopt;
        const std::vector<int32_t> &references = t->script().references;
        if (value)
            return *value < references.size() ? _templates.find(templateIdFrom(uint32_t(references[*value]), t->id()))
                                              : nullptr;
    }
    return nullptr;
}

void ScriptMachine::bootFrom(ScriptFrame &frame, std::span<const uint32_t> w) {
    const uint32_t command = w[0];
    const bool byTemplate = command == kBootTemplate || command == kBootTemplateMessage ||
                            command == kBootNetTemplate || command == kBootNetTemplateMessage;
    const bool message = command == kBootObjectMessage || command == kBootTemplateMessage ||
                         command == kBootNetObjectMessage || command == kBootNetTemplateMessage;
    const size_t id = byTemplate ? 1 + kPartWords : 1;
    if (w.size() < id + kPartWords)
        return;
    const ScriptTemplate *is =
        byTemplate ? _templates.find(*part(frame, w.subspan(1))) : templateOf(frame, w.subspan(1));
    uint32_t *out = part(frame, w.subspan(id));
    if (!is) {
        addUnsupported("booting " + nameAt(frame, w[1] >> 16) + ", whose template isn't there");
        *out = 0;
        return;
    }
    const bool shared = command == kBootNetObject || command == kBootNetTemplate || command == kBootNetObjectMessage ||
                        command == kBootNetTemplateMessage;
    ScriptObject &made = boot(*is, frame.object->context, shared);
    *out = made.id;
    const size_t name = id + kPartWords;
    if (message && w.size() > name) {
        const Arguments given = argumentsOf(frame, w.subspan(name + 1));
        call(made, nameAt(frame, w[name]), given.values);
    }
}

void ScriptMachine::runThreads(ScriptFrame &frame, std::span<const uint32_t> w) {
    if (w.empty())
        return;
    const uint32_t name = w.size() > 1 ? w[1] : UINT32_MAX;
    ScriptObject &self = *frame.object;
    switch (w[0]) {
    case kRunThread:
    case kChangeState: {
        const ScriptRoutine *state = frame.routine->owner->stateOfName(*self.is, name);
        if (!state) {
            addUnsupported("a state that " + self.is->name() + " hasn't: " + nameAt(frame, name));
            return;
        }
        // One that's running isn't started again (0x6c0190), and only such a one's state can change (0x6c0360).
        if (threadOf(self, state->thread)->running == (w[0] == kChangeState))
            start(self, *state);
        return;
    }
    case kStopThread: {
        if (ScriptThread *t = threadOf(self, nameAt(frame, name))) {
            t->running = false;
            t->cursor.finished |= t == frame.thread;
        }
        return;
    }
    case kStopObject:
        if (w.size() > kPartWords)
            // Not itself, which an A-wing that looks for its pilot finds (0x5c7780).
            if (ScriptObject *o = object(*part(frame, w.subspan(1))); o && o != &self)
                stop(*o);
        return;
    case kStopSelf:
        stop(self);
        return;
    case kEndProcess:
        _ended = true;
        return;
    case kBootObject:
    case kBootTemplate:
    case kBootObjectMessage:
    case kBootTemplateMessage:
    case kBootNetObject:
    case kBootNetTemplate:
    case kBootNetObjectMessage:
    case kBootNetTemplateMessage:
        bootFrom(frame, w);
        return;
    default:
        addUnsupported(text::format("command 3b/%x", w[0]));
        return;
    }
}

const ScriptMachine::Links &ScriptMachine::linksOf(const ScriptTemplate &code, const ScriptTemplate &object) const {
    Links &links = _links[{&code, &object}];
    const std::vector<Script::Name> &names = code.script().names;
    if (links.slots.empty() && !names.empty())
        for (const Script::Name &n : names)
            links.slots.push_back(n.library >= kVariable && n.library <= kStructureArray
                                      ? object.slot(n.library, n.type, n.name)
                                      : nullptr);
    return links;
}

const ScriptSlot *ScriptMachine::slotOf(const ScriptFrame &frame, uint32_t name) const {
    const Links &links = linksOf(*frame.routine->owner, *frame.object->is);
    return name < links.slots.size() ? links.slots[name] : nullptr;
}

uint32_t ScriptMachine::typeOf(const ScriptFrame &frame, std::span<const uint32_t> w) const {
    if (w.size() < kPartWords)
        return 0;
    const uint32_t which = w[0] >> 16;
    uint32_t type = 0;
    switch (w[0] & 0xfff) {
    case kValue:
    case kConst:
        return which;
    case kEnum:
        return kInt;
    case kEventFunction:
        if (frame.event)
            if (const auto it = frame.event->find(which); it != frame.event->end())
                type = it->second.type;
        break;
    case kMessageArgument:
        if (const auto it = frame.routine->argumentPlaces.find(which); it != frame.routine->argumentPlaces.end())
            type = frame.routine->argumentTypes[it->second];
        break;
    default:
        if (const ScriptSlot *slot = slotOf(frame, which))
            type = slot->type;
        break;
    }
    const auto member = memberOf(type, wordsOf(type) > 1 || type == kColor ? w[1] >> 16 : 0);
    return member ? member->type : type;
}

uint32_t *ScriptMachine::part(const ScriptFrame &frame, std::span<const uint32_t> w) {
    uint32_t *out = scratch();
    if (w.size() < kPartWords)
        return out;
    const uint32_t library = w[0] & 0xfff;
    const uint32_t which = w[0] >> 16;
    // A structure, or a member of it.
    const auto within = [&](uint32_t type, uint32_t *structure, size_t room) {
        const auto member = memberOf(type, wordsOf(type) > 1 || type == kColor ? w[1] >> 16 : 0);
        if (!member) {
            addUnsupported(text::format("member %u of a %x", w[1] >> 16, type));
            return structure;
        }
        if (!member->computed)
            return member->offset < room ? structure + member->offset : out;
        const ScriptValue v = computeMember(type, w[1] >> 16, {structure, std::min<size_t>(room, wordsOf(type))});
        std::copy(v.begin(), v.end(), out);
        return out;
    };
    switch (library) {
    case 0: // left out by the line, as for an argument added to a message later
        return out;
    case kValue:
        *out = w[1];
        return out;
    case kConst:
        if (const auto constant = constantOf(which, w[1] >> 16))
            std::copy(constant->begin(), constant->end(), out);
        else
            addUnsupported(text::format("constant %u of a %x", w[1] >> 16, which));
        return out;
    case kEnum:
        *out = uint32_t(int32_t(int16_t(w[1] >> 16)));
        return out;
    case kVariable:
    case kStructure: {
        const ScriptSlot *slot = slotOf(frame, which);
        std::vector<uint32_t> &data = frame.object->data;
        if (!slot || slot->offset + wordsOf(slot->type) > data.size())
            break;
        return within(slot->type, data.data() + slot->offset, data.size() - slot->offset);
    }
    case kResource:
        if (const ScriptSlot *slot = slotOf(frame, which)) {
            *out = slot->offset;
            return out;
        }
        break;
    case kArray:
    case kStructureArray: {
        const ScriptSlot *slot = slotOf(frame, which);
        std::vector<uint32_t> &data = frame.object->data;
        if (!slot)
            break;
        uint32_t index = w[1] & kIndexMask;
        if (!(w[1] & kIndexGiven)) {
            const ScriptSlot *by = slotOf(frame, index);
            if (!by)
                break;
            index = data[by->offset];
        }
        // Past its end there's a zero to read, and nowhere to write (0x65ba30).
        if (index >= data[slot->offset])
            return out;
        const uint32_t words = library == kStructureArray ? wordsOf(slot->type) : 1;
        const size_t at = size_t(slot->offset) + 1 + size_t(index) * words;
        return at + words <= data.size() ? within(slot->type, data.data() + at, data.size() - at) : out;
    }
    case kMessageArgument:
        if (const auto it = frame.routine->argumentPlaces.find(which);
            it != frame.routine->argumentPlaces.end() && it->second < frame.arguments.size())
            return within(frame.routine->argumentTypes[it->second], frame.arguments[it->second], kMostWords);
        break;
    case kEventFunction:
        if (frame.event) {
            const auto it = frame.event->find(which);
            if (it != frame.event->end()) {
                std::copy(it->second.value.begin(), it->second.value.end(), out);
                return within(it->second.type, out, kMostWords);
            }
        }
        break;
    case kSystemVariable: {
        const auto it = _systemVariables.find({which, w[1] >> 16});
        if (it != _systemVariables.end()) {
            *out = it->second();
            return out;
        }
        addUnsupported(text::format("system variable %x.%u", which, w[1] >> 16));
        return out;
    }
    default:
        break;
    }
    const std::vector<Script::Name> &names = frame.routine->owner->script().names;
    addUnsupported(text::format("part %x %s.%u, which %s hasn't", library,
                                which < names.size() ? names[which].name.c_str() : "?", w[1] >> 16,
                                frame.object->is->name().c_str()));
    return out;
}

const uint32_t *ScriptMachine::evaluate(const ScriptFrame &frame, std::span<const uint32_t> words) {
    return words.size() > kPartWords ? operate(frame, words) : part(frame, words);
}

bool isMarked(const ScriptObject &object, const uint32_t *flags) {
    return (object.flags[0] & flags[0]) == flags[2] && (object.flags[1] & flags[1]) == flags[3];
}

// ObjectID's Find: the object a variable is for, in one of four ways
// (0x642e20); or of those that are marked some way (0x643300).
void ScriptMachine::findObject(ScriptCall &c, bool marked) {
    enum : uint32_t { kFirst = 0, kNextAfter = 2, kAtIndex = 4, kCount = 6 };
    constexpr size_t kFor = 1;
    constexpr size_t kFlags = kFor + kPartWords;
    const size_t kWay = kFlags + (marked ? kPartWords : 0);
    if (c.words.size() <= kWay)
        return;
    const uint32_t *flags = marked ? c.at(kFlags) : nullptr;
    const ScriptTemplate *is = templateOf(c.frame, c.words.subspan(kFor));
    if (!is)
        return;
    uint32_t *out = c.at(kFor);
    const uint32_t way = c.words[kWay];
    const bool given = way == kAtIndex || way == kCount;
    uint32_t *number = given ? c.at(kWay + 1) : scratch();
    uint32_t count = 0;
    uint32_t found = 0;
    for (const ScriptObject *o : objects()) {
        if (!o->is->isA(*is) || (way == kNextAfter && o->id <= *out) || (flags && !isMarked(*o, flags)))
            continue;
        ++count;
        if (!found && (way != kAtIndex || count > *number))
            found = o->id;
    }
    if (way == kCount)
        *number = count;
    else
        *out = found;
}

// Copies a variable of another object's into one of this one's.
void ScriptMachine::copyFrom(ScriptCall &c, ScriptObject &from) {
    if (c.words.size() < 3 * kPartWords)
        return;
    ScriptFrame there;
    there.object = &from;
    there.routine = c.frame.routine;
    const std::span<const uint32_t> what = c.words.subspan(kPartWords);
    const uint32_t type = typeOf(there, what);
    const uint32_t *value = part(there, what);
    uint32_t *out = c.at(2 * kPartWords);
    if (type == kString)
        setString(out, string(value));
    else
        std::copy_n(value, std::min(wordsOf(type), kMostWords), out);
}

void ScriptMachine::addOwnCommands() {
    setCommand(kObjectID, kFind, [this](ScriptCall &c) { findObject(c, false); });
    setCommand(kObjectID, kFindMarked, [this](ScriptCall &c) { findObject(c, true); });
    setCommand(kObjectID, kCopy, [this](ScriptCall &c) {
        if (ScriptObject *from = object(c.bits(0)))
            copyFrom(c, *from);
    });
    // And from a template, as its objects start.
    setCommand(kTemplateID, kCopy, [this](ScriptCall &c) {
        if (const ScriptTemplate *is = _templates.find(c.bits(0))) {
            ScriptObject from;
            from.is = is;
            from.data = is->data();
            copyFrom(c, from);
        }
    });
    addContextCommands();
}

void ScriptMachine::addContextCommands() {
    const auto of = [this](uint32_t command, std::function<void(ScriptObject &)> does) {
        setCommand(kObjectID, command, [this, does = std::move(does)](ScriptCall &c) {
            if (ScriptObject *o = object(c.bits(0)))
                does(*o);
        });
    };
    of(kCreateContext, [this](ScriptObject &o) {
        _contexts.push_back(o.context);
        o.context = uint32_t(_contexts.size() - 1);
    });
    setCommand(kObjectID, kSwitchContext, [this](ScriptCall &c) {
        const ScriptObject *within = object(c.bits(0));
        const ScriptObject *o = object(c.bits(3));
        if (within && o && o->context)
            _contexts[o->context] = within->context;
    });
    of(kDeleteContext, [this](ScriptObject &o) { stopContext(o.context); });
    of(kSetPauseClock, [](ScriptObject &o) { o.whilePaused = true; });
    of(kClearPauseClock, [](ScriptObject &o) { o.whilePaused = false; });
    of(kRemoveFromSave, [](ScriptObject &o) { o.unsaved = true; });
    of(kSleep, [](ScriptObject &o) { o.asleep = true; });
    of(kAwaken, [](ScriptObject &o) { o.asleep = false; });
    setCommand(kSystem, kPauseGame, [this](ScriptCall &) { pause(true); });
    setCommand(kSystem, kResumeGame, [this](ScriptCall &) { pause(false); });
}

void ScriptMachine::keep(Snapshot &s) {
    s(_sent, _strings, _generator, _shared, _steps, _heldSteps, _sharing, _held, _contexts);
    keepObjects(s, _objects);
    keepObjects(s, _sharedObjects);
}

void ScriptMachine::keepObjects(Snapshot &s, std::vector<std::unique_ptr<ScriptObject>> &objects) {
    auto count = uint32_t(objects.size());
    s(count);
    if (s.isLoading())
        objects.clear();
    for (uint32_t i = 0; i < count && !s.failed(); ++i) {
        if (s.isLoading())
            objects.emplace_back();
        keepObject(s, objects[i]);
    }
}

void ScriptMachine::keepObject(Snapshot &s, std::unique_ptr<ScriptObject> &object) {
    bool is = object && !object->stopped && !object->unsaved;
    s(is);
    if (!is)
        return;
    if (s.isLoading())
        object = std::make_unique<ScriptObject>();
    ScriptObject &o = *object;
    uint32_t id = o.is ? o.is->id() : 0;
    s(id, o.id, o.data, o.context, o.flags, o.asleep);
    o.is = _templates.find(id);
    if (!o.is || o.data.size() != o.is->data().size())
        return s.fail();
    o.threads.resize(o.is->threads().size());
    for (size_t i = 0; i < o.threads.size(); ++i) {
        ScriptThread &t = o.threads[i];
        std::string state = t.state ? t.state->name : std::string();
        bool has = t.state != nullptr;
        s(has, state, t.cursor, t.running, t.starts);
        if (has)
            t.state = o.is->state(o.is->threads()[i], state);
        if (has && !t.state)
            s.fail();
    }
}

} // namespace reluva::gamepp
