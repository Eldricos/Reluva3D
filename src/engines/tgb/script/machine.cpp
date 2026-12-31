// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/script/machine.h"

#include "common/text.h"
#include "engines/tgb/script/compiler.h"
#include "engines/tgb/script/values.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <tuple>

namespace reluva::tgb {

namespace {

// How many calls can be within one another. The program has no limit, and
// ends when its stack is full.
constexpr size_t kMostFrames = 500;
constexpr uint32_t kStepsBetweenAsking = 4096; // whether to give up

constexpr const char *kTypedFile = "<input>"; // what a text that isn't a file's is called in the log

// What 0 / 0 and the like give: the program's processor makes it negative,
// which its text shows, and others don't.
double settled(double value, double a, double b) {
    if (std::isnan(value) && !std::isnan(a) && !std::isnan(b))
        return std::copysign(std::numeric_limits<double>::quiet_NaN(), -1.0);
    return value;
}

int64_t remainder(int64_t a, int64_t b) {
    if (b == 0 || b == -1)
        return 0;
    return a % b;
}

int64_t shifted(int64_t value, int64_t by, bool left) {
    constexpr int kBits = 64;
    const int count = uint8_t(uint64_t(by));
    if (count >= kBits)
        return !left && value < 0 ? -1 : 0;
    return left ? int64_t(uint64_t(value) << count) : value >> count;
}

} // namespace

std::string Answer::toText() const {
    switch (kind) {
    case Kind::kInteger:
        return integerText(integer);
    case Kind::kNumber:
        return numberText(number);
    default:
        return text;
    }
}

double Answer::toNumber() const {
    return kind == Kind::kInteger ? integer : kind == Kind::kNumber ? number : textNumber(text);
}

int64_t Answer::toInteger() const {
    return kind == Kind::kInteger ? integer : kind == Kind::kNumber ? wholeNumber(number) : textInteger(text);
}

void Variable::set(int64_t value) {
    _kind = Answer::Kind::kInteger;
    const auto low = uint32_t(uint64_t(value));
    _integer = int32_t(low);
    // As the program has it: -1 in a variable is 4294967295 in a sum.
    _number = float(low);
}

void Variable::set(double value) {
    _kind = Answer::Kind::kNumber;
    _number = float(value);
    _integer = int32_t(uint32_t(uint64_t(wholeNumber(_number))));
}

void Variable::set(const std::string &value) {
    _kind = Answer::Kind::kText;
    _integer = textInteger(value);
    _number = textNumber(value);
    _text = value;
}

std::string Variable::text() const {
    return _kind == Answer::Kind::kText      ? _text
           : _kind == Answer::Kind::kInteger ? integerText(_integer)
                                             : numberText(_number);
}

// An operation, with its names and places looked up.
struct Machine::Step {
    Op op = Op::kReturn;
    uint32_t place = 0;
    int64_t integer = 0;
    double number = 0;
    size_t target = 0; // of a jump, as a step
    std::string text;
    Name name = nullptr;
    Name space = nullptr;
    Name package = nullptr;
    std::vector<Name> arguments;
};

struct LoadedScript {
    std::string file;
    std::vector<Machine::Step> steps;
    std::vector<ScriptParts::LineMark> lineMarks;

    // As the program tells it: a function's last line can be shown for what
    // comes after the function, and the script's last statement has no line.
    uint32_t lineOf(uint32_t place) const {
        for (size_t n = 0; n + 1 < lineMarks.size(); n++)
            if (lineMarks[n].place <= place && place < lineMarks[n + 1].place)
                return lineMarks[n].line;
        return 0;
    }
};

struct Machine::Frame {
    std::shared_ptr<const LoadedScript> program;
    const Namespace *space = nullptr;
    size_t layer = 0;
    size_t at = 0; // the step it's at
    std::unordered_map<Name, Variable> *locals = nullptr;
};

Machine::Machine(ScriptFiles files, Host host) : _files(std::move(files)), _host(std::move(host)) {
    _words = {_names.add("class"), _names.add("superClass"), _names.add("$instantGroup")};
    addObjectClasses(*this);
    addTextFunctions(*this);
    addNumberFunctions(*this);
    addProgramFunctions(*this);
    addFileFunctions(*this);
    _objects = std::make_unique<Objects>(*this);
}

Machine::~Machine() = default;

// What scripts can use.

void Machine::addFunction(std::string_view name, size_t least, size_t most, Function::Native run) {
    Function &function = _plain.functions[_names.add(name)];
    function.native = std::move(run);
    function.least = least;
    function.most = most;
}

void Machine::addClass(std::string_view name, std::string_view parent,
                       std::function<std::unique_ptr<Object>(Name)> make) {
    const Name added = _names.add(name);
    _classes[added] = {added, std::string(parent), std::move(make)};
    if (!parent.empty())
        space(name).parent = &space(parent);
    else
        space(name);
}

Object &Machine::create(std::string_view className) {
    const ObjectClass &made = _classes.at(_names.add(className));
    return *_objects->find(_objects->add(made.make(made.name), nullptr, &space(className)));
}

void Machine::addMethod(std::string_view className, std::string_view name, size_t least, size_t most,
                        Function::Method run) {
    Function &function = space(className).functions[_names.add(name)];
    function.method = std::move(run);
    function.least = least;
    function.most = most;
}

bool Machine::isClass(std::string_view name, std::string_view base) const {
    for (std::string at(name); !at.empty();) {
        if (text::equalsIgnoreCase(at, base))
            return true;
        const auto found = _classes.find(_names.find(at));
        at = found == _classes.end() ? "" : found->second.parent;
    }
    return false;
}

// Variables.

std::string Machine::variable(std::string_view name) const {
    const auto found = _globals.find(_names.find(name));
    return found == _globals.end() ? "" : found->second.text();
}

void Machine::setVariable(std::string_view name, const std::string &value) {
    _globals[_names.add(name)].set(value);
}

std::vector<std::pair<Name, const Variable *>> Machine::variablesMatching(std::string_view pattern) const {
    std::vector<std::pair<Name, const Variable *>> found;
    for (const auto &[name, variable] : _globals)
        if (text::matchGlob(*name, pattern))
            found.emplace_back(name, &variable);
    std::stable_sort(found.begin(), found.end(),
                     [](const auto &a, const auto &b) { return text::toLower(*a.first) < text::toLower(*b.first); });
    return found;
}

void Machine::deleteVariables(std::string_view pattern) {
    std::erase_if(_globals, [&](const auto &variable) { return text::matchGlob(*variable.first, pattern); });
    _variable = nullptr;
}

Variable *Machine::findVariable(Frame &frame, Name name, bool make) {
    if (!name)
        return nullptr;
    std::unordered_map<Name, Variable> &variables = name->starts_with('%') ? *frame.locals : _globals;
    if (make)
        return &variables[name];
    const auto found = variables.find(name);
    return found == variables.end() ? nullptr : &found->second;
}

// Functions and packages.

Namespace &Machine::space(std::string_view name) {
    const Name key = _names.add(name);
    std::unique_ptr<Namespace> &space = _spaces[key];
    if (!space) {
        space = std::make_unique<Namespace>();
        space->name = key;
    }
    return *space;
}

// Looks through so many of the active packages, the last put on first, then
// at what's under them all, and then does the same for the parent.
Machine::Found Machine::findFunction(const Namespace *space, Name name, size_t layers) const {
    for (; space; space = space->parent, layers = _active.size()) {
        for (size_t n = std::min(layers, _active.size()); n-- > 0;) {
            const auto found = _active[n]->functions.find({space, name});
            if (found != _active[n]->functions.end())
                return {&found->second, space, n + 1};
        }
        const auto found = space->functions.find(name);
        if (found != space->functions.end())
            return {&found->second, space, 0};
    }
    return {};
}

// What "Parent::" calls: what the function that's running is over.
Machine::Found Machine::findNext(const Frame &frame, Name name) const {
    if (!frame.space)
        return {};
    if (frame.layer > 0)
        return findFunction(frame.space, name, frame.layer - 1);
    return findFunction(frame.space->parent, name, _active.size());
}

const Function *Machine::findMethod(const Object &object, std::string_view name) const {
    const Name known = _names.find(name);
    return known ? findFunction(object.space(), known, _active.size()).function : nullptr;
}

const Function *Machine::findFunction(std::string_view name) const {
    const Name known = _names.find(name);
    return known ? findFunction(&_plain, known, _active.size()).function : nullptr;
}

bool Machine::link(const std::string &name, Namespace &parent) {
    Namespace &child = space(name);
    if (child.parent && child.parent != &parent) {
        log(Tone::kError, "Error: cannot change namespace parent linkage for " + *child.name + " from " +
                              *child.parent->name + " to " + *parent.name + ".");
        return false;
    }
    for (const Namespace *above = &parent; above; above = above->parent)
        if (above == &child)
            return false;
    child.parent = &parent;
    child.links++;
    return true;
}

bool Machine::unlink(const std::string &name, const Namespace &parent) {
    Namespace &child = space(name);
    if (!child.parent)
        return true;
    if (child.parent != &parent) {
        log(Tone::kError,
            "Error, cannot unlink namespace parent linkage for " + *child.name + " for " + *child.parent->name + ".");
        return false;
    }
    // A class of the program's is under its parent for good.
    if (child.links > 0 && --child.links == 0)
        child.parent = nullptr;
    return true;
}

void Machine::activatePackage(std::string_view name) {
    const auto found = _packages.find(_names.find(name));
    if (found != _packages.end() && std::find(_active.begin(), _active.end(), &found->second) == _active.end())
        _active.push_back(&found->second);
}

void Machine::deactivatePackage(std::string_view name) {
    const auto found = _packages.find(_names.find(name));
    if (found != _packages.end())
        _active.erase(std::find(_active.begin(), _active.end(), &found->second), _active.end());
}

bool Machine::isPackage(std::string_view name) const {
    return _packages.count(_names.find(name)) != 0;
}

void Machine::declare(Frame &frame, const Step &step) {
    if (!step.name)
        return;
    Namespace &in = step.space ? space(*step.space) : _plain;
    Function function;
    function.program = frame.program;
    function.start = frame.at;
    if (step.package) {
        Package &package = _packages[step.package];
        package.name = step.package;
        package.functions[{&in, step.name}] = std::move(function);
    } else {
        in.functions[step.name] = std::move(function);
    }
}

// The log.

void Machine::log(Tone tone, const std::string &text) const {
    if (!_host.log)
        return;
    // The program's log shows a tab so.
    std::string shown = text;
    std::replace(shown.begin(), shown.end(), '\t', '^');
    for (const std::string &line : text::split(shown, '\n'))
        _host.log(tone, line);
}

void Machine::logHere(Tone tone, const std::string &text) const {
    if (_frames.empty()) {
        log(tone, text);
        return;
    }
    const Frame &frame = *_frames.back();
    const uint32_t line = frame.program->lineOf(frame.program->steps[frame.at].place);
    log(tone, frame.program->file + " (" + std::to_string(line) + "): " + text);
}

std::string Machine::expandPath(std::string_view path) const {
    const std::string script = _frames.empty() ? "" : _frames.back()->program->file;
    if (path.starts_with("~/"))
        return script.substr(0, script.find('/')) + std::string(path.substr(1));
    if (path.starts_with("./"))
        return script.substr(0, script.rfind('/') + 1) + std::string(path.substr(2));
    return std::string(path);
}

int32_t Machine::nextRandom() {
    // The seed times 16807, modulo 2^31 - 1, in 32 bits. A seed that's 0 or
    // negative goes on as such, which that way of doing it isn't meant for
    // (0x4b2a79).
    constexpr int32_t kFactor = 16807;
    constexpr int32_t kModulus = 0x7fffffff;
    constexpr int32_t kQuotient = kModulus / kFactor;
    constexpr int32_t kRemainder = kModulus % kFactor;
    if (_randomSeed <= kQuotient) {
        _randomSeed = int32_t(uint32_t(_randomSeed) * uint32_t(kFactor)) % kModulus;
        return _randomSeed;
    }
    const int32_t next = _randomSeed % kQuotient * kFactor - _randomSeed / kQuotient * kRemainder;
    _randomSeed = next > 0 ? next : next + kModulus;
    return _randomSeed;
}

// Calls for later.

int32_t Machine::schedule(int32_t milliseconds, const Object *object, bool isMethod, Arguments call) {
    // A negative time is a very long one, as it is for the program.
    const uint64_t due = std::min<uint64_t>(uint64_t(_time) + uint32_t(milliseconds), UINT32_MAX);
    const int32_t number = _nextEvent++;
    _events.push_back({uint32_t(due), number, object ? object->id() : 0, isMethod, std::move(call)});
    return number;
}

void Machine::cancel(int32_t event) {
    std::erase_if(_events, [&](const Event &e) { return e.number == event; });
}

bool Machine::isPending(int32_t event) const {
    return std::any_of(_events.begin(), _events.end(), [&](const Event &e) { return e.number == event; });
}

void Machine::advance(uint32_t milliseconds) {
    _objects->freeRemoved();
    const uint32_t until = _time + std::min(milliseconds, UINT32_MAX - _time);
    while (!_hasQuit) {
        // Those due at the same time are called in the order they were asked for.
        const auto next = std::min_element(_events.begin(), _events.end(), [](const Event &a, const Event &b) {
            return std::tie(a.time, a.number) < std::tie(b.time, b.number);
        });
        if (next == _events.end() || next->time > until)
            break;
        const Event event = std::move(*next);
        _events.erase(next);
        _time = std::max(_time, event.time);
        Object *const object = event.object ? _objects->find(event.object) : nullptr;
        if ((event.object && !object) || event.call.empty())
            continue;
        const Arguments arguments(event.call.begin() + 1, event.call.end());
        if (event.isMethod)
            callMethod(*object, event.call[0], arguments);
        else
            call(event.call[0], arguments);
    }
    _time = until;
}

// Running.

std::shared_ptr<const LoadedScript> Machine::prepare(const CompiledScript &script, const std::string &file) {
    std::vector<Instruction> code;
    if (Error err = script.takeApart(code)) {
        log(Tone::kError, file + ": " + err.message);
        return nullptr;
    }
    std::unordered_map<uint32_t, size_t> places;
    for (size_t n = 0; n < code.size(); n++)
        places.emplace(code[n].place, n);
    auto program = std::make_shared<LoadedScript>();
    program->file = file;
    program->lineMarks = script.lineMarks();
    program->steps.reserve(code.size() + 1);
    const auto name = [&](const Instruction &from, size_t n) {
        return from.operands[n].text.empty() ? nullptr : _names.add(from.operands[n].text);
    };
    for (const Instruction &from : code) {
        Step to;
        to.op = from.op;
        to.place = from.place;
        for (const Operand &operand : from.operands) {
            if (operand.kind == Operand::Kind::kPlace) {
                const auto place = places.find(operand.code);
                to.target = place == places.end() ? code.size() : place->second;
            } else if (operand.kind == Operand::Kind::kNumber) {
                to.number = script.numbers(from.inFunction)[operand.code];
            } else if (operand.kind == Operand::Kind::kCount) {
                to.integer = operand.code;
            } else if (operand.kind == Operand::Kind::kText || operand.kind == Operand::Kind::kCharacter) {
                to.text = operand.text;
            }
        }
        if (!from.operands.empty() && from.operands[0].kind == Operand::Kind::kName)
            to.name = name(from, 0);
        if (from.op == Op::kDeclareFunction) {
            constexpr size_t kFirstArgument = 6;
            to.space = name(from, 1);
            to.package = name(from, 2);
            for (size_t n = kFirstArgument; n < from.operands.size(); n++)
                to.arguments.push_back(name(from, n));
        } else if (from.op == Op::kCall || from.op == Op::kFindAndCall) {
            to.space = name(from, 1);
        }
        program->steps.push_back(std::move(to));
    }
    // Whatever goes past the end returns.
    Step last;
    last.place = uint32_t(script.code().size());
    program->steps.push_back(last);
    return program;
}

std::shared_ptr<const LoadedScript> Machine::compile(std::string_view text, const std::string &file) {
    const CompiledText compiled = compileScript(text);
    if (compiled.errorLine) {
        log(Tone::kError,
            file.empty() ? "parse error" : file + " Line: " + std::to_string(compiled.errorLine) + " - parse error");
        return nullptr;
    }
    const std::string shown = file.empty() ? kTypedFile : file;
    for (const CompiledText::Message &message : compiled.messages)
        log(Tone::kWarning, shown + " (" + std::to_string(message.line) + "): " + message.text);
    return prepare(compiled.script, shown);
}

bool Machine::runFile(const std::string &name) {
    const std::string file = expandPath(name);
    if (file.find('.') == std::string::npos) {
        log(Tone::kError, "exec: invalid script file name " + file + ".");
        return false;
    }
    std::shared_ptr<const LoadedScript> program;
    if (const auto text = _files.read(file)) {
        if (text->empty()) {
            log(Tone::kError, "exec: invalid script file " + file + ".");
            return false;
        }
        log(Tone::kPlain, "Compiling " + file + "...");
        program = compile({reinterpret_cast<const char *>(text->data()), text->size()}, file);
    } else if (const auto compiled = _files.read(file + ".dso")) {
        CompiledScript script;
        if (Error err = script.read(*compiled))
            log(Tone::kError, file + ": " + err.message);
        else
            program = prepare(script, file);
    } else {
        log(Tone::kError, "Missing file: " + file + "!");
        return false;
    }
    if (!program)
        return false;
    log(Tone::kPlain, "Loading compiled script " + file + ".");
    runWhole(program);
    return true;
}

std::string Machine::evaluate(const std::string &text) {
    const std::shared_ptr<const LoadedScript> program = compile(text, "");
    return program ? runWhole(program) : "";
}

// It has the "%" variables of what runs it, a file as well as a text.
std::string Machine::runWhole(const std::shared_ptr<const LoadedScript> &program) {
    Frame frame;
    frame.program = program;
    frame.locals = _frames.empty() ? &_outerLocals : _frames.back()->locals;
    return run(frame, 0);
}

std::string Machine::call(const std::string &name, const Arguments &arguments) {
    const Name known = _names.find(name);
    const Found found = known ? findFunction(&_plain, known, _active.size()) : Found();
    if (!found.function) {
        log(Tone::kWarning, name + ": Unknown command.");
        return {};
    }
    if (found.function->program)
        return runFunction(found, arguments);
    return runNative(*found.function, nullptr, "(null)", known, arguments).toText();
}

std::optional<std::string> Machine::callMethod(Object &object, std::string_view name, const Arguments &arguments) {
    const Name known = _names.find(name);
    const Found found = known ? findFunction(object.space(), known, _active.size()) : Found();
    if (!found.function)
        return std::nullopt;
    if (!found.function->program)
        return runNative(*found.function, &object, "(null)", known, arguments).toText();
    Arguments all = {integerText(object.id())};
    all.insert(all.end(), arguments.begin(), arguments.end());
    return runFunction(found, all);
}

std::string Machine::runFunction(const Found &found, const Arguments &arguments) {
    const std::shared_ptr<const LoadedScript> program = found.function->program;
    const Step &declared = program->steps[found.function->start];
    std::unordered_map<Name, Variable> locals;
    for (size_t n = 0; n < declared.arguments.size() && n < arguments.size(); n++)
        if (declared.arguments[n])
            locals[declared.arguments[n]].set(arguments[n]);
    Frame frame;
    frame.program = program;
    frame.space = found.space;
    frame.layer = found.layer;
    frame.locals = &locals;
    std::string answer = run(frame, found.function->start + 1);
    _variable = nullptr; // it may be one of those that go here
    return answer;
}

Answer Machine::runNative(const Function &known, Object *object, const std::string &prefix, Name name,
                          const Arguments &arguments) {
    // A copy, as a script that it runs may put another in its place.
    const Function function = known;
    if (arguments.size() < function.least || arguments.size() > function.most) {
        const std::string text = prefix + "::" + *name + " - wrong number of arguments.";
        // One that the program calls itself has no script to tell of.
        if (prefix == "(null)")
            log(Tone::kWarning, text);
        else
            logHere(Tone::kWarning, text);
        return {};
    }
    if (function.native)
        return function.native(*this, arguments);
    // Without an object there's nothing for it to do.
    return object ? function.method(*this, *object, arguments) : Answer();
}

int64_t Machine::takeInteger() {
    if (_integers.empty())
        return 0;
    const int64_t value = _integers.back();
    _integers.pop_back();
    return value;
}

double Machine::takeNumber() {
    if (_numbers.empty())
        return 0;
    const double value = _numbers.back();
    _numbers.pop_back();
    return value;
}

// The last text, which leaves an empty one in its place.
std::string Machine::takeText() {
    return std::exchange(_texts.back(), {});
}

std::string Machine::run(Frame &frame, size_t start) {
    if (_frames.size() >= kMostFrames) {
        logHere(Tone::kError, "Too many calls within one another.");
        return {};
    }
    const size_t integers = _integers.size();
    const size_t numbers = _numbers.size();
    const size_t calls = _calls.size();
    _texts.emplace_back();
    const size_t texts = _texts.size();
    _frames.push_back(&frame);
    for (size_t at = start; at < frame.program->steps.size();) {
        frame.at = at;
        const Op op = frame.program->steps[at].op;
        if (++_steps % kStepsBetweenAsking == 0 && _host.givesUp && _host.givesUp())
            _isGivenUp = true;
        if (op == Op::kReturn || _isGivenUp)
            break;
        at++;
        step(frame, at);
        // Code that takes more than it has may only take its own.
        _integers.resize(std::max(_integers.size(), integers));
        _numbers.resize(std::max(_numbers.size(), numbers));
        _calls.resize(std::max(_calls.size(), calls));
        _texts.resize(std::max(_texts.size(), texts));
    }
    _frames.pop_back();
    if (_frames.empty())
        _isGivenUp = false;
    std::string answer = std::move(_texts.back());
    _integers.resize(integers);
    _numbers.resize(numbers);
    _calls.resize(calls);
    _texts.resize(texts - 1);
    return answer;
}

// `at` is the next step to do, which a jump changes.
void Machine::step(Frame &frame, size_t &at) {
    const Step &step = frame.program->steps[frame.at];
    const auto jumpIf = [&](bool jump) { at = jump ? step.target : at; };
    const auto compare = [&](auto test) {
        const double a = takeNumber();
        const double b = takeNumber();
        _integers.push_back(test(a, b) ? 1 : 0);
    };
    const auto bits = [&](auto work) {
        const int64_t a = takeInteger();
        const int64_t b = takeInteger();
        _integers.push_back(work(a, b));
    };
    const auto sum = [&](auto work) {
        const double a = takeNumber();
        const double b = takeNumber();
        _numbers.push_back(settled(work(a, b), a, b));
    };
    const auto take = [&](bool isDone) {
        // The value stays as the answer, or makes way for the next.
        if (isDone)
            at = step.target;
        else
            takeInteger();
    };
    const auto last = [](auto &stack) { return stack.empty() ? 0 : stack.back(); };

    switch (step.op) {
    case Op::kDeclareFunction:
        declare(frame, step);
        at = step.target;
        break;
    case Op::kCreateObject:
        createObject(step, at);
        break;
    case Op::kRegisterObject:
        registerObject(step.integer != 0);
        break;
    case Op::kFinishObject:
        if (step.integer == 0)
            takeInteger();
        break;
    case Op::kGoIfNumberZero:
        jumpIf(takeNumber() == 0);
        break;
    case Op::kGoIfZero:
        jumpIf(takeInteger() == 0);
        break;
    case Op::kGoIfNumber:
        jumpIf(takeNumber() != 0);
        break;
    case Op::kGoIfNotZero:
        jumpIf(takeInteger() != 0);
        break;
    case Op::kGoIfZeroOrTake:
        take(last(_integers) == 0);
        break;
    case Op::kGoIfNotZeroOrTake:
        take(last(_integers) != 0);
        break;
    case Op::kGo:
        at = step.target;
        break;
    case Op::kReturn: // run() ends at it
    case Op::kDebuggerStop:
        break;

    case Op::kEqual:
        compare([](double a, double b) { return a == b; });
        break;
    case Op::kNotEqual:
        compare([](double a, double b) { return a != b; });
        break;
    case Op::kGreater:
        compare([](double a, double b) { return a > b; });
        break;
    case Op::kGreaterOrEqual:
        compare([](double a, double b) { return a >= b; });
        break;
    case Op::kLess:
        compare([](double a, double b) { return a < b; });
        break;
    case Op::kLessOrEqual:
        compare([](double a, double b) { return a <= b; });
        break;

    case Op::kBitXor:
        bits([](int64_t a, int64_t b) { return a ^ b; });
        break;
    case Op::kBitAnd:
        bits([](int64_t a, int64_t b) { return a & b; });
        break;
    case Op::kBitOr:
        bits([](int64_t a, int64_t b) { return a | b; });
        break;
    case Op::kRemainder:
        bits(remainder);
        break;
    case Op::kShiftRight:
        bits([](int64_t a, int64_t b) { return shifted(a, b, false); });
        break;
    case Op::kShiftLeft:
        bits([](int64_t a, int64_t b) { return shifted(a, b, true); });
        break;
    case Op::kBoth:
        bits([](int64_t a, int64_t b) { return int64_t(a && b); });
        break;
    case Op::kEither:
        bits([](int64_t a, int64_t b) { return int64_t(a || b); });
        break;
    case Op::kNot:
        _integers.push_back(takeInteger() == 0 ? 1 : 0);
        break;
    case Op::kNotNumber:
        _integers.push_back(takeNumber() == 0 ? 1 : 0);
        break;
    case Op::kBitNot:
        _integers.push_back(~takeInteger());
        break;

    case Op::kAdd:
        sum([](double a, double b) { return a + b; });
        break;
    case Op::kSubtract:
        sum([](double a, double b) { return a - b; });
        break;
    case Op::kMultiply:
        sum([](double a, double b) { return a * b; });
        break;
    case Op::kDivide:
        sum([](double a, double b) { return a / b; });
        break;
    case Op::kNegate:
        _numbers.push_back(-takeNumber());
        break;

    case Op::kVariable:
        _variable = findVariable(frame, step.name, false);
        break;
    case Op::kMakeVariable:
        _variable = findVariable(frame, step.name, true);
        break;
    case Op::kNamedVariable: {
        const Name name = _names.find(_texts.back());
        _variable = name ? findVariable(frame, name, false) : nullptr;
        break;
    }
    case Op::kMakeNamedVariable:
        _variable = findVariable(frame, _names.add(_texts.back()), true);
        break;
    case Op::kVariableToInteger:
        _integers.push_back(_variable ? _variable->integer() : 0);
        break;
    case Op::kVariableToNumber:
        _numbers.push_back(_variable ? _variable->number() : 0);
        break;
    case Op::kVariableToText:
        _texts.back() = _variable ? _variable->text() : "";
        break;
    case Op::kIntegerToVariable:
        if (_variable)
            _variable->set(int64_t(last(_integers)));
        break;
    case Op::kNumberToVariable:
        if (_variable)
            _variable->set(double(last(_numbers)));
        break;
    case Op::kTextToVariable:
        if (_variable)
            _variable->set(_texts.back());
        break;

    case Op::kObject: {
        const Object *const object = _objects->find(_texts.back());
        _object = object ? object->id() : 0;
        _isMadeObject = false;
        break;
    }
    case Op::kNewObject:
        _isMadeObject = true;
        break;
    case Op::kField:
        _field = step.name;
        _fieldIndex.clear();
        break;
    case Op::kFieldIndex:
        _fieldIndex = _texts.back();
        break;
    case Op::kFieldToInteger:
        _integers.push_back(uint32_t(textInteger(getField())));
        break;
    case Op::kFieldToNumber:
        _numbers.push_back(textNumber(getField()));
        break;
    case Op::kFieldToText:
        _texts.back() = getField();
        break;
    case Op::kIntegerToField:
        setField(integerText(last(_integers)));
        break;
    case Op::kNumberToField:
        setField(numberText(last(_numbers)));
        break;
    case Op::kTextToField:
        setField(_texts.back());
        break;

    case Op::kTextToInteger:
        _integers.push_back(textInteger(_texts.back()));
        break;
    case Op::kTextToNumber:
        _numbers.push_back(textNumber(_texts.back()));
        break;
    case Op::kDropText:
        break;
    case Op::kNumberToInteger:
        _integers.push_back(wholeNumber(takeNumber()));
        break;
    case Op::kNumberToText:
        _texts.back() = numberText(takeNumber());
        break;
    case Op::kDropNumber:
        takeNumber();
        break;
    case Op::kIntegerToNumber:
        _numbers.push_back(double(takeInteger()));
        break;
    case Op::kIntegerToText:
        _texts.back() = integerText(takeInteger());
        break;
    case Op::kDropInteger:
        takeInteger();
        break;
    case Op::kInteger:
        _integers.push_back(step.integer);
        break;
    case Op::kNumber:
        _numbers.push_back(step.number);
        break;
    case Op::kTaggedText:
        _texts.back() = '\x01' + call("addTaggedString", {step.text}).substr(1);
        break;
    case Op::kText:
        _texts.back() = step.text;
        break;
    case Op::kName:
        _texts.back() = step.name ? *step.name : "";
        break;

    case Op::kFindAndCall:
    case Op::kCall:
        callFromScript(frame, step, at);
        break;
    case Op::kNextTextAfterCharacter:
        _texts.back() += step.text;
        _texts.emplace_back();
        break;
    case Op::kNextTextAfterUnderscore:
        _texts.back() += '_';
        _texts.emplace_back();
        break;
    case Op::kNextText:
    case Op::kNextTextAfterNul:
        _texts.emplace_back();
        break;
    case Op::kJoinText: {
        const std::string end = takeText();
        _texts.pop_back();
        if (!_texts.empty())
            _texts.back() += end;
        break;
    }
    case Op::kPreviousText:
        _texts.pop_back();
        break;
    case Op::kCompareText: {
        const std::string b = takeText();
        _texts.pop_back();
        const std::string a = _texts.empty() ? "" : takeText();
        _integers.push_back(text::equalsIgnoreCase(a, b) ? 1 : 0);
        break;
    }
    case Op::kStartCall:
        _calls.emplace_back();
        break;
    case Op::kEndArgument:
        if (!_calls.empty())
            _calls.back().push_back(takeText());
        break;
    }
}

void Machine::callFromScript(Frame &frame, const Step &step, size_t &at) {
    enum : int64_t { kFunction, kMethod, kParent };
    Arguments arguments;
    if (!_calls.empty()) {
        arguments = std::move(_calls.back());
        _calls.pop_back();
    }
    _texts.back().clear();
    if (!step.name)
        return;
    Object *object = nullptr;
    Found found;
    std::string prefix;
    if (step.integer == kMethod) {
        const std::string which = arguments.empty() ? "" : arguments[0];
        object = _objects->find(which);
        if (!object) {
            logHere(Tone::kWarning,
                    "Unable to find object: '" + which + "' attempting to call function '" + *step.name + "'");
            return;
        }
        found = findFunction(object->space(), step.name, _active.size());
        prefix = *object->space()->name;
    } else if (step.integer == kParent) {
        found = findNext(frame, step.name);
        if (frame.space && frame.space->name)
            object = arguments.empty() ? nullptr : _objects->find(arguments[0]);
        prefix = found.space && found.space->name ? *found.space->name : "";
    } else {
        const Namespace *in = &_plain;
        if (step.space) {
            const auto known = _spaces.find(step.space);
            in = known == _spaces.end() ? nullptr : known->second.get();
            prefix = *step.space;
        }
        found = findFunction(in, step.name, _active.size());
    }
    if (!found.function) {
        if (step.integer == kFunction) {
            logHere(Tone::kWarning, "Unable to find function " + (step.space ? *step.space + "::" : "") + *step.name);
        } else {
            logHere(Tone::kWarning, "Unknown command " + *step.name + ".");
            if (step.integer == kMethod)
                log(Tone::kWarning, "  Object " + describe(*object));
        }
        return;
    }
    if (found.function->program) {
        std::string answer = runFunction(found, arguments);
        _texts.back() = std::move(answer);
        return;
    }
    if (found.function->method && !arguments.empty())
        arguments.erase(arguments.begin());
    const Answer answer = runNative(*found.function, object, prefix, step.name, arguments);
    // A number that's wanted as one never becomes a text, which has only six
    // of its digits.
    const Op next = frame.program->steps[at].op;
    if (next == Op::kTextToNumber)
        _numbers.push_back(answer.toNumber());
    else if (next == Op::kTextToInteger)
        _integers.push_back(answer.toInteger());
    else if (next != Op::kDropText)
        _texts.back() = answer.toText();
    if (next == Op::kTextToNumber || next == Op::kTextToInteger || next == Op::kDropText)
        at++;
}

std::string Machine::describe(const Object &object) const {
    std::string text = object.name() ? *object.name() : "";
    text += "(" + integerText(object.id()) + ")";
    const char *between = " ";
    for (const Namespace *space = object.space(); space; space = space->parent) {
        text += between + *space->name;
        between = " -> ";
    }
    return text;
}

// Objects.

void Machine::createObject(const Step &step, size_t &at) {
    Arguments arguments;
    if (!_calls.empty()) {
        arguments = std::move(_calls.back());
        _calls.pop_back();
    }
    arguments.resize(std::max<size_t>(arguments.size(), 2));
    const auto found = _classes.find(_names.find(arguments[0]));
    if (found == _classes.end() || !found->second.make) {
        logHere(Tone::kError, "Unable to instantiate non-conobject class " + arguments[0] + ".");
        at = step.target;
        return;
    }
    _making = {};
    _making.isDatablock = step.integer != 0;
    if (_making.isDatablock)
        // A datablock written again changes the one there is.
        if (const Object *const there = _objects->find(arguments[1]);
            there && there->className() == found->second.name) {
            _making.id = there->id();
            return;
        }
    _making.object = found->second.make(found->second.name);
    _making.name = arguments[1].empty() ? nullptr : _names.add(arguments[1]);
    if (!step.name)
        return;
    const Object *const parent = _objects->find(*step.name);
    if (!parent) {
        logHere(Tone::kError, "Unable to find parent object " + *step.name + " for " + *found->second.name + ".");
        return;
    }
    for (const Name linked : {_words.className, _words.superClassName})
        _making.object->setField(*this, linked, "", parent->field(*this, linked, ""));
    _making.object->copyFields(*this, *parent);
}

void Machine::registerObject(bool isOutermost) {
    const int64_t in = _integers.empty() ? 0 : _integers.back();
    if (_making.object) {
        const Name className = _making.object->className();
        const Name name = _making.name;
        _making.id = _objects->add(std::move(_making.object), name, &space(*className));
    }
    // What it does as it's put in may have made another.
    const uint32_t id = _making.id;
    if (Object *const object = _objects->find(id)) {
        Object *group = in ? _objects->find(uint32_t(in)) : _objects->find(variable(*_words.instantGroup));
        if (auto *const set = dynamic_cast<SetObject *>(group))
            _objects->put(*object, *set);
    }
    if (isOutermost)
        takeInteger();
    _integers.push_back(id);
}

Object *Machine::madeObject() {
    return _making.object ? _making.object.get() : _objects->find(_making.id);
}

Object *Machine::fieldObject() {
    return _isMadeObject ? madeObject() : _objects->find(_object);
}

std::string Machine::getField() {
    const Object *const object = fieldObject();
    return object && _field ? object->field(*this, _field, _fieldIndex) : "";
}

void Machine::setField(const std::string &value) {
    Object *const object = fieldObject();
    if (object && _field)
        object->setField(*this, _field, _fieldIndex, value);
}

} // namespace reluva::tgb
