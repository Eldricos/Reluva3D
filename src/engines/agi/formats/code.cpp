// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Reading the code of a logic (docs/engines/agi/games/mumg/formats/logic.md),
// as the interpreter runs it (0x293a).

#include "engines/agi/formats/code.h"

#include <cstdio>
#include <set>

namespace reluva::agi {

namespace {

// The bytes that aren't commands.
constexpr uint8_t kIfMark = 0xff; // around an `if`'s tests
constexpr uint8_t kGotoMark = 0xfe;
constexpr uint8_t kNotMark = 0xfd; // before the test it negates
constexpr uint8_t kOrMark = 0xfc;  // around the tests of an "or"

std::string hex(size_t offset) {
    char text[16];
    std::snprintf(text, sizeof(text), "%04x", unsigned(offset));
    return text;
}

/** Reads the code from its start; fails once, with where. */
class CodeReader {
public:
    explicit CodeReader(std::span<const uint8_t> code) : _code(code) {}

    bool atEnd() const { return _at >= _code.size(); }
    size_t at() const { return _at; }
    const Error &error() const { return _error; }

    void fail(const std::string &why) {
        if (_error.ok)
            _error = Error::fail(why + " at " + hex(_at));
    }

    uint8_t byte() {
        if (!_error.ok || atEnd()) {
            fail("the code is cut short");
            return 0;
        }
        return _code[_at++];
    }

    uint16_t word() {
        const uint8_t low = byte();
        return uint16_t(low | byte() << 8);
    }

    std::vector<uint8_t> bytes(size_t count) {
        std::vector<uint8_t> out;
        for (size_t i = 0; i < count && _error.ok; ++i)
            out.push_back(byte());
        return out;
    }

private:
    std::span<const uint8_t> _code;
    size_t _at = 0;
    Error _error;
};

Test readTest(CodeReader &in, uint8_t number, bool negated) {
    Test test;
    test.negated = negated;
    test.command = findTest(number);
    if (!test.command) {
        in.fail("test " + std::to_string(number) + " isn't known");
        return test;
    }
    if (number == kSaidTest) {
        const size_t count = in.byte();
        for (size_t i = 0; i < count && in.error().ok; ++i)
            test.words.push_back(in.word());
    } else {
        test.arguments = in.bytes(test.command->arguments.size());
    }
    return test;
}

void readIf(CodeReader &in, Instruction &out) {
    out.kind = Instruction::Kind::kIf;
    bool negated = false;
    bool inOr = false;
    while (in.error().ok) {
        const uint8_t next = in.byte();
        if (next == kIfMark)
            break;
        if (next == kOrMark) {
            inOr = !inOr;
            if (inOr)
                out.tests.emplace_back();
        } else if (next == kNotMark) {
            negated = !negated;
        } else {
            if (!inOr)
                out.tests.emplace_back();
            out.tests.back().push_back(readTest(in, next, negated));
            negated = false;
        }
    }
    const size_t skip = in.word();
    out.target = in.at() + skip;
}

std::string argumentText(char kind, uint8_t value, const Logic &logic) {
    if (kind == 'n')
        return std::to_string(value);
    // The numbers scripts give messages start at 1 (0x21ee).
    if (kind == 'm' && value >= 1 && value <= logic.messages.size()) {
        std::string text = "\"";
        for (const char c : logic.messages[value - 1])
            text += c == '\n' ? std::string("\\n") : std::string(1, c);
        return text + "\"";
    }
    return kind + std::to_string(value);
}

std::string callText(const Command &command, const std::vector<uint8_t> &arguments, const Logic &logic) {
    std::string text = std::string(command.name) + "(";
    for (size_t i = 0; i < arguments.size(); ++i)
        text += (i ? ", " : "") + argumentText(command.arguments[i], arguments[i], logic);
    return text + ")";
}

std::string testText(const Test &test, const Logic &logic) {
    std::string text = test.negated ? "not " : "";
    if (test.command->number != kSaidTest)
        return text + callText(*test.command, test.arguments, logic);
    text += std::string(test.command->name) + "(";
    for (size_t i = 0; i < test.words.size(); ++i)
        text += (i ? ", " : "") + std::to_string(test.words[i]);
    return text + ")";
}

} // namespace

Error parseCode(std::span<const uint8_t> code, std::vector<Instruction> &out) {
    out.clear();
    CodeReader in(code);
    while (!in.atEnd() && in.error().ok) {
        Instruction instruction;
        instruction.offset = in.at();
        const uint8_t next = in.byte();
        if (next == kIfMark) {
            readIf(in, instruction);
        } else if (next == kGotoMark) {
            instruction.kind = Instruction::Kind::kGoto;
            const auto distance = int16_t(in.word());
            instruction.target = size_t(ptrdiff_t(in.at()) + distance);
        } else {
            instruction.action = findAction(next);
            if (instruction.action)
                instruction.arguments = in.bytes(instruction.action->arguments.size());
            else
                in.fail("action " + std::to_string(next) + " isn't known");
        }
        out.push_back(std::move(instruction));
    }
    if (!in.error().ok)
        return in.error();

    std::set<size_t> starts = {code.size()};
    for (const Instruction &instruction : out)
        starts.insert(instruction.offset);
    for (const Instruction &instruction : out)
        if (instruction.kind != Instruction::Kind::kAction && !starts.contains(instruction.target))
            return Error::fail("the jump at " + hex(instruction.offset) + " goes to where no instruction starts");
    return Error::success();
}

std::string describe(const Instruction &instruction, const Logic &logic) {
    switch (instruction.kind) {
    case Instruction::Kind::kAction:
        return callText(*instruction.action, instruction.arguments, logic);
    case Instruction::Kind::kGoto:
        return "goto " + hex(instruction.target);
    case Instruction::Kind::kIf:
        break;
    }
    std::string text = "if ";
    for (size_t i = 0; i < instruction.tests.size(); ++i) {
        const auto &group = instruction.tests[i];
        text += i ? " and " : "";
        text += group.size() > 1 ? "(" : "";
        for (size_t j = 0; j < group.size(); ++j)
            text += (j ? " or " : "") + testText(group[j], logic);
        text += group.size() > 1 ? ")" : "";
    }
    return text + " else goto " + hex(instruction.target);
}

} // namespace reluva::agi
