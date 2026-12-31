// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/formats/script_listing.h"

#include "engines/gamepp/formats/script_libraries.h"

#include "common/bytes.h"
#include "common/text.h"

#include <algorithm>
#include <array>
#include <bit>
#include <functional>
#include <span>

namespace reluva::gamepp {

namespace {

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

// The network library's commands with text in the line itself (0x472e50):
// the makers' notes to themselves, one that puts it in a String, and one
// that looks an argument of the program's up by it.
constexpr uint32_t kNote = 0x3c0000;
constexpr uint32_t kNoteWithValue = 0x3c0001;
constexpr uint32_t kTextToString = 0x5a0000;
constexpr uint32_t kProgramArgument = 0x5a0064;

bool hasText(uint32_t command) {
    return command == kNote || command == kNoteWithValue || command == kTextToString || command == kProgramArgument;
}

class Lister {
public:
    Lister(const Script &script, const ScriptWords &words) : _script(script), _words(words) {}

    /** What the code that follows was called with: it reads them by number. */
    void setArguments(const std::vector<Script::Argument> *arguments) { _arguments = arguments; }
    uint64_t unknownWords() const { return _unknown; }
    /** Where to count the operators of the lines read. */
    void countIn(std::map<ScriptUse, uint64_t> *uses) { _uses = uses; }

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
        if (line.library == kNetwork && hasText(command)) {
            const size_t at = command == kNote ? 1 : 1 + kOperandWords;
            return library(line.library) + ": " + commandName(line.library, command) + " " +
                   (at > 1 && at <= w.size() ? operand(w.subspan(1)) + ", " : "") + "\"" +
                   textIn(w.subspan(std::min(at, w.size()))) + "\"";
        }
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
        const std::string text = textIn(words);
        return text.substr(0, text.find('\0'));
    }

public:
    std::string nameOf(uint32_t index) const {
        const auto &names = _script.names;
        return index < names.size() && !names[index].name.empty() ? names[index].name : text::format("#%u", index);
    }

private:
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

    bool isNamed(uint32_t library, uint32_t name) const {
        return name < _script.names.size() && _script.names[name].library == library;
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
            // Some lines were pasted from other scripts, and their numbers lead
            // nowhere in this one's names; the program then finds nothing
            // (0x506150). No operator's library is below the types.
            return isNamed(library, which) || which < kFirstType;
        case kValue:
        case kConst:
            // A type's operators have these numbers too, but no such word two on.
            return which >= kFirstType && (w[2] == kUnset || w[2] == 0 || !operatorAt(w[0]));
        case kEventFunction:
        case kMessageArgument:
            return which < kMostArguments;
        case kSystemVariable:
            return which >= kFirstType && !operatorAt(w[0]);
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
        case kVariable:
        case kStructure:
        case kResource:
        case kArray:
        case kStructureArray:
        case kTemplateFlag:
            if (!isNamed(w[0] & 0xfff, which))
                return "nothing";
            break;
        default:
            break;
        }
        switch (w[0] & 0xfff) {
        case kValue:
            return value(which, w[1]);
        case kSystemVariable:
            return library(which) + text::format(" variable %u", member);
        case kConst:
            return library(which) + text::format(" constant %x", w[1]);
        case kArray:
        case kStructureArray:
            return nameOf(which) + "[" +
                   (w[1] & kDirectIndex ? text::format("%u", w[1] & 0x7fff) : nameOf(w[1] & 0xffff)) + "]" + dotted;
        case kEventFunction:
            return text::format("event argument %u", which) + dotted;
        case kMessageArgument:
            return argumentName(which) + dotted;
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
                    if (number + 1 == option)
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
                if (_uses)
                    ++(*_uses)[{true, word >> 16, word & 0xffff}];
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
    std::string argumentName(uint32_t number) const {
        if (_arguments)
            for (const Script::Argument &a : *_arguments)
                if (a.number == number)
                    return a.name;
        return text::format("argument %u", number);
    }

    const std::vector<Script::Argument> *_arguments = nullptr;
    uint64_t _unknown = 0;
    std::map<ScriptUse, uint64_t> *_uses = nullptr;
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
            [&](const Script::Array &a) { return typed(a.data) + "[" + lister.nameOf(a.sizeName) + "]"; });
    declare(out, "structure array", script.structureArrays,
            [&](const Script::Structure &s) { return typed(s.data) + "[" + lister.nameOf(s.words) + "]"; });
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

void countUses(const Script &script, const ScriptWords &words, std::map<ScriptUse, uint64_t> &out) {
    Lister lister(script, words);
    lister.countIn(&out);
    forEachSection(script,
                   [&](const std::string &, const std::vector<Script::Argument> *, const Script::Section &section) {
                       for (uint32_t i = 0; section.code && i < section.code->lines; ++i) {
                           const ScriptLine line = lineOf(*section.code, i);
                           if (line.off)
                               continue;
                           lister.line(line);
                           if (line.library >= kFirstType && !line.words.empty())
                               ++out[{false, line.library, line.words[0]}];
                       }
                   });
}

} // namespace reluva::gamepp
