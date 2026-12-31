// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/formats/script_listing.h"

#include "common/bytes.h"
#include "common/text.h"

#include <algorithm>
#include <array>
#include <bit>
#include <functional>
#include <span>

namespace reluva::gamepp {

namespace {

// The libraries an operand can belong to: what a part of an expression is.
enum : uint32_t {
    kValue = 0x20,
    kConst = 0x21,
    kVariable = 0x22,
    kStructure = 0x23,
    kResource = 0x24,
    kArray = 0x25,
    kStructureArray = 0x26,
    kEventFunction = 0x29,
    kTemplateFlag = 0x2b,
    kEnum = 0x2d,
    kMessageArgument = 0x39, // and, as a line's, a message sent
};
// The language's own lines, that need a word said of them.
enum : uint32_t {
    kRun = 0x3b,
    kNoop = 0x80,
    kComment = 0x81,
    kCallParent = 0x83,
    kStop = 0x84,
    kWaitForever = 0x8b,
    kElse = 0x9d,
    kElseIf = 0x9e,
    kIf = 0x9c,
    kEndIf = 0x9f,
    kWhile = 0xa4,
    kEndWhile = 0xa5,
    kDo = 0xa8,
    kUntil = 0xa9,
    kLoopVar = 0xaa,
    kLoopForever = 0xab,
    kLoop = 0xac,
    kEndLoop = 0xad,
    kFor = 0xb0,
    kEndFor = 0xb1,
    kSwitch = 0xb4,
    kCase = 0xb5,
    kCaseRange = 0xb6,
    kOrCase = 0xb7,
    kOrCaseRange = 0xb8,
    kDefaultCase = 0xb9,
    kEndSwitch = 0xba,
};
constexpr uint32_t kFirstType = 0x180; // the libraries from here on are types, and commands
constexpr uint32_t kBool = 0x200;
constexpr uint32_t kInt = 0x208;
constexpr uint32_t kFloat = 0x20d;
constexpr uint32_t kAngle = 0x212;

constexpr uint32_t kOperandWords = 3;
constexpr uint32_t kMostArguments = 0x100; // more than any event has
constexpr uint32_t kDirectIndex = 0x8000;  // an array's index given as a number, not a variable
constexpr uint32_t kEndOperator = 10;      // ends an assignment
constexpr uint32_t kUnset = 0xffffffff;

// A line that needs nothing after its name: the words that follow are
// where it jumps, or left over from what it was before.
bool standsAlone(uint32_t library) {
    constexpr std::array kAlone = {
        uint32_t(kNoop),   uint32_t(kCallParent),  uint32_t(kStop),     uint32_t(kWaitForever), uint32_t(kElse),
        uint32_t(kEndIf),  uint32_t(kEndWhile),    uint32_t(kDo),       uint32_t(kLoopForever), uint32_t(kEndLoop),
        uint32_t(kEndFor), uint32_t(kDefaultCase), uint32_t(kEndSwitch)};
    return std::find(kAlone.begin(), kAlone.end(), library) != kAlone.end();
}

// How many words saying where a line jumps come before its expression.
size_t jumpWords(uint32_t library) {
    switch (library) {
    case kIf:
    case kElseIf:
    case kCase:
    case kCaseRange:
    case kOrCase:
    case kOrCaseRange:
        return 2;
    case kWhile:
    case kUntil:
    case kLoopVar:
    case kLoop:
    case kFor:
    case kSwitch:
        return 1;
    default:
        return 0;
    }
}

// How many operands come before the name of what a line sends, runs or
// boots; -1 for a line without one.
int operandsBeforeName(uint32_t library, uint32_t command) {
    if (library == kMessageArgument) {
        switch (command) {
        case 0x05: // Send
        case 0x0a: // Call
        case 0x14: // Send Net
            return 1;
        case 0x07: // Send Self
        case 0x0f: // Call Self
        case 0x19: // Send Net Self
            return 0;
        default:
            return -1;
        }
    }
    switch (command) {
    case 0x00: // Run Thread
    case 0x05: // Stop Thread
    case 0x0a: // Change State
        return 0;
    case 0x11: // Boot Object Message
    case 0x2a: // Boot Net Object Message
        return 1;
    case 0x12: // Boot Template Message
    case 0x2b: // Boot Net Template Message
        return 2;
    default:
        return -1;
    }
}

class Lister {
public:
    Lister(const Script &script, const ScriptWords &words) : _script(script), _words(words) {}

    /** What the code that follows was called with: it reads them by number. */
    void setArguments(const std::vector<Script::Argument> *arguments) { _arguments = arguments; }
    uint64_t unknownWords() const { return _unknown; }

    std::string library(uint32_t id) const {
        const auto it = _words.libraries.find(id);
        return it != _words.libraries.end() && !it->second.name.empty() ? it->second.name : text::format("%x", id);
    }

    std::string line(const ScriptLine &line) {
        const std::span<const uint32_t> w = line.words;
        if (line.library == kComment)
            return "// " + comment(w);
        if (standsAlone(line.library))
            return library(line.library);
        if (line.library < kFirstType && line.library != kMessageArgument && line.library != kRun)
            return library(line.library) + " " + expression(w, std::min(jumpWords(line.library), w.size()), " ");
        if (w.empty())
            return library(line.library);
        const uint32_t command = w[0];
        if (line.library >= kFirstType)
            return library(line.library) + ": " + commandName(line.library, command) + " " + expression(w, 1, ", ");
        std::string out = commandName(line.library, command);
        size_t at = 1;
        const int before = operandsBeforeName(line.library, command);
        for (int i = 0; i < before && at + kOperandWords <= w.size(); ++i, at += kOperandWords)
            out += (i ? ", " : " ") + operand(w.subspan(at));
        if (before >= 0 && at < w.size())
            out += (before > 0 ? ", " : " ") + nameOf(w[at++]);
        const std::string rest = expression(w, at, ", ");
        return rest.empty() ? out : out + (before >= 0 ? ", " : " ") + rest;
    }

private:
    static std::string comment(std::span<const uint32_t> words) {
        std::string bytes(words.size() * 4, '\0');
        for (size_t i = 0; i < words.size(); ++i)
            writeLE32(&bytes[i * 4], words[i]);
        // Its length in a byte, and a NUL.
        bytes.erase(0, 1);
        return bytes.substr(0, bytes.find('\0'));
    }

    std::string nameOf(uint32_t index) const {
        const auto &names = _script.names;
        return index < names.size() && !names[index].name.empty() ? names[index].name : text::format("#%u", index);
    }

    std::string commandName(uint32_t library, uint32_t command) const {
        const auto it = _words.libraries.find(library);
        if (it != _words.libraries.end()) {
            const auto found = it->second.commands.find(command);
            if (found != it->second.commands.end() && !found->second.name.empty())
                return found->second.name;
        }
        return text::format("%x", command);
    }

    const ScriptFunction *operatorAt(uint32_t word) const {
        const auto it = _words.libraries.find(word >> 16);
        if (it == _words.libraries.end())
            return nullptr;
        const auto found = it->second.operators.find(word & 0xffff);
        return found != it->second.operators.end() ? &found->second : nullptr;
    }

    // Whether an operand starts here, rather than an operator or a plain number.
    bool isOperand(std::span<const uint32_t> w) const {
        if (w.size() < kOperandWords)
            return false;
        const uint32_t library = w[0] & 0xfff;
        const uint32_t quick = w[0] >> 12 & 0xf;
        const uint32_t which = w[0] >> 16;
        if (quick)
            return (quick == 1 && (library == kVariable || library == kStructure)) ||
                   (quick == 2 && library == kConst) || (quick == 3 && library == kValue);
        switch (library) {
        case kVariable:
        case kStructure:
        case kResource:
        case kArray:
        case kStructureArray:
        case kTemplateFlag:
            return which < _script.names.size() && _script.names[which].library == library;
        case kValue:
        case kConst:
            // A type's operators have these numbers too, but no such word two on.
            return which >= kFirstType && (w[2] == kUnset || w[2] == 0 || !operatorAt(w[0]));
        case kEventFunction:
        case kMessageArgument:
            return which < kMostArguments && w[2] == 0;
        case kEnum:
            return which < kFirstType && (w[2] == kUnset || w[2] == 0);
        default:
            return false;
        }
    }

    std::string operand(std::span<const uint32_t> w) const {
        const uint32_t which = w[0] >> 16;
        // A member of a structure, or an enumeration's option.
        const uint32_t member = w[1] >> 16;
        const std::string dotted = member ? text::format(".%u", member) : "";
        switch (w[0] & 0xfff) {
        case kValue:
            return value(which, w[1]);
        case kConst:
            return library(which) + text::format(" constant %x", w[1]);
        case kArray:
        case kStructureArray:
            return nameOf(which) + "[" +
                   (w[1] & kDirectIndex ? text::format("%u", w[1] & 0x7fff) : nameOf(w[1] & 0xffff)) + "]" + dotted;
        case kEventFunction:
            return text::format("event argument %u", which) + dotted;
        case kMessageArgument:
            return (_arguments && which < _arguments->size() ? (*_arguments)[which].name
                                                             : text::format("argument %u", which)) +
                   dotted;
        case kTemplateFlag:
            return nameOf(which) + "." + flagOption(which, member);
        case kEnum: {
            const auto it = _words.enumerations.find(which);
            if (it == _words.enumerations.end())
                return text::format("enumeration %u.%u", which, member);
            const auto option = it->second.options.find(int32_t(member));
            return it->second.name + "." +
                   (option != it->second.options.end() ? option->second : text::format("%u", member));
        }
        default:
            return nameOf(which) + dotted;
        }
    }

    std::string flagOption(uint32_t name, uint32_t option) const {
        for (const Script::Flag &flag : _script.flags)
            if (name < _script.names.size() && flag.name == _script.names[name].name)
                for (const auto &[text, number] : flag.options)
                    if (number == option)
                        return text;
        return text::format("%u", option);
    }

    std::string value(uint32_t type, uint32_t bits) const {
        switch (type) {
        case kBool:
            return bits ? "true" : "false";
        case kInt:
            return text::format("%d", int32_t(bits));
        case kFloat:
            return text::format("%g", double(std::bit_cast<float>(bits)));
        case kAngle:
            return text::format("%.4g degrees", double(int32_t(bits)) * 360 / 65536);
        default:
            return library(type) + text::format(" %x", bits);
        }
    }

    // Operands and what's done with them, in the order they're worked out:
    // each operator takes what's so far and the operands after it.
    std::string expression(std::span<const uint32_t> words, size_t at, const char *between) {
        std::string out;
        const char *next = "";
        while (at < words.size()) {
            const std::span<const uint32_t> w = words.subspan(at);
            if (isOperand(w)) {
                out += next + operand(w);
                next = between;
                at += kOperandWords;
                continue;
            }
            ++at;
            const uint32_t word = w[0];
            if (word >> 16 >= kFirstType && word >> 16 != 0xffff) {
                const ScriptFunction *f = operatorAt(word);
                if (!f && !_words.libraries.empty())
                    ++_unknown;
                else if ((word & 0xffff) == kEndOperator)
                    continue;
                // "Arithmetic\+": the editor's menu, then the operator.
                std::string name = f && !f->name.empty() ? f->name.substr(f->name.find('\\') + 1)
                                                         : library(word >> 16) + text::format(".%x", word & 0xffff);
                out += (out.empty() ? "" : " ") + name;
                next = " ";
                continue;
            }
            if (word > 0xffff && int32_t(word) > 0)
                ++_unknown;
            out += next + (int32_t(word) >= -0xffff && int32_t(word) <= 0xffff ? text::format("%d", int32_t(word))
                                                                               : text::format("{%x}", word));
            next = between;
        }
        return out;
    }

    const Script &_script;
    const ScriptWords &_words;
    const std::vector<Script::Argument> *_arguments = nullptr;
    uint64_t _unknown = 0;
};

using EachSection = std::function<void(const std::string &title, const std::vector<Script::Argument> *arguments,
                                       const Script::Section &section)>;

void forEachSection(const Script &script, const EachSection &each) {
    for (const auto &event : script.events)
        if (event)
            each("event " + event->section.name, nullptr, event->section);
    for (const auto &message : script.messages)
        if (message)
            each("message " + message->section.name, &message->arguments, message->section);
    for (const auto &thread : script.threads)
        if (thread)
            for (const auto &state : thread->states)
                if (state)
                    each("thread " + thread->name + ", state " + state->section.name, nullptr, state->section);
}

template<typename Item, typename Say>
void declare(std::vector<std::string> &out, const char *what, const std::vector<std::optional<Item>> &items, Say say) {
    for (const auto &item : items)
        if (item)
            out.push_back(std::string(what) + " " + say(*item));
}

} // namespace

std::vector<std::string> listScript(const Script &script, const ScriptWords &words) {
    std::vector<std::string> out;
    Lister lister(script, words);
    const auto typed = [&](const Script::Data &d) { return lister.library(d.type) + " " + d.name; };
    for (const Script::Flag &flag : script.flags) {
        std::string options;
        for (const auto &[name, number] : flag.options)
            options += (options.empty() ? "" : ", ") + name;
        out.push_back("flag " + flag.name + ": " + options);
    }
    declare(out, "variable", script.variables, [&](const Script::Variable &v) { return typed(v.data); });
    declare(out, "structure", script.structures, [&](const Script::Structure &s) { return typed(s.data); });
    declare(out, "array", script.arrays,
            [&](const Script::Array &a) { return typed(a.data) + text::format("[%u]", a.size); });
    declare(out, "structure array", script.structureArrays, [&](const Script::Structure &s) { return typed(s.data); });
    declare(out, "resource", script.resources,
            [&](const Script::Resource &r) { return typed(r.data) + ": " + r.file; });

    forEachSection(script, [&](const std::string &title, const std::vector<Script::Argument> *arguments,
                               const Script::Section &section) {
        std::string heading = title;
        if (arguments) {
            heading += "(";
            for (const Script::Argument &a : *arguments)
                heading += (&a == arguments->data() ? "" : ", ") + lister.library(a.type) + " " + a.name;
            heading += ")";
        }
        out.emplace_back();
        out.push_back(heading);
        if (!section.code)
            return;
        lister.setArguments(arguments);
        for (uint32_t i = 0; i < section.code->lines; ++i) {
            const ScriptLine line = lineOf(*section.code, i);
            out.push_back((line.off ? "-   " : "    ") + std::string(size_t(line.indent) * 4, ' ') + lister.line(line));
        }
    });
    return out;
}

ScriptReading readingOf(const Script &script, const ScriptWords &words) {
    ScriptReading out;
    Lister lister(script, words);
    forEachSection(script, [&](const std::string &, const std::vector<Script::Argument> *arguments,
                               const Script::Section &section) {
        if (!section.code)
            return;
        lister.setArguments(arguments);
        for (uint32_t i = 0; i < section.code->lines; ++i) {
            const uint64_t before = lister.unknownWords();
            lister.line(lineOf(*section.code, i));
            ++out.lines;
            out.withUnknownWords += lister.unknownWords() != before;
        }
    });
    return out;
}

} // namespace reluva::gamepp
