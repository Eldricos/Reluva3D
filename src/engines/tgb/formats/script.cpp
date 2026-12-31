// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/formats/script.h"

#include "common/bytes.h"
#include "common/stream.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#include <set>
#include <utility>

namespace reluva::tgb {

namespace {

constexpr uint32_t kVersion = 0x24;

// Each operation's name, and what follows it: a letter a code.
//   n a name    p a place in the code    c a count or a flag
//   t a text    d a number's index       k a character
struct OpInfo {
    const char *name;
    const char *operands;
};
constexpr std::array<OpInfo, kOpCount> kOps = {{
    {"function", "nnncpc"}, // then a name for each argument
    {"create object", "ncp"},
    {"register object", "c"},
    {"finish object", "c"},
    {"go if number zero", "p"},
    {"go if zero", "p"},
    {"go if number not zero", "p"},
    {"go if not zero", "p"},
    {"go if zero, or take", "p"},
    {"go if not zero, or take", "p"},
    {"go", "p"},
    {"return", ""},
    {"equal", ""},
    {"greater", ""},
    {"greater or equal", ""},
    {"less", ""},
    {"less or equal", ""},
    {"not equal", ""},
    {"bit xor", ""},
    {"remainder", ""},
    {"bit and", ""},
    {"bit or", ""},
    {"not", ""},
    {"not number", ""},
    {"bit not", ""},
    {"shift right", ""},
    {"shift left", ""},
    {"both", ""},
    {"either", ""},
    {"add", ""},
    {"subtract", ""},
    {"multiply", ""},
    {"divide", ""},
    {"negate", ""},
    {"variable", "n"},
    {"make variable", "n"},
    {"named variable", ""},
    {"make named variable", ""},
    {"variable to integer", ""},
    {"variable to number", ""},
    {"variable to text", ""},
    {"integer to variable", ""},
    {"number to variable", ""},
    {"text to variable", ""},
    {"object", ""},
    {"new object", ""},
    {"field", "n"},
    {"field index", ""},
    {"field to integer", ""},
    {"field to number", ""},
    {"field to text", ""},
    {"integer to field", ""},
    {"number to field", ""},
    {"text to field", ""},
    {"text to integer", ""},
    {"text to number", ""},
    {"drop text", ""},
    {"number to integer", ""},
    {"number to text", ""},
    {"drop number", ""},
    {"integer to number", ""},
    {"integer to text", ""},
    {"drop integer", ""},
    {"integer", "c"},
    {"number", "d"},
    {"tagged text", "t"},
    {"text", "t"},
    {"name", "n"},
    {"find and call", "nnc"},
    {"call", "nnc"},
    {"next text", ""},
    {"next text after", "k"},
    {"next text after _", ""},
    {"next text after nul", ""},
    {"join text", ""},
    {"previous text", ""},
    {"compare text", ""},
    {"end argument", ""},
    {"start call", ""},
    {"debugger stop", ""},
}};

Operand::Kind kindOf(char letter) {
    switch (letter) {
    case 'n':
        return Operand::Kind::kName;
    case 'p':
        return Operand::Kind::kPlace;
    case 't':
        return Operand::Kind::kText;
    case 'd':
        return Operand::Kind::kNumber;
    case 'k':
        return Operand::Kind::kCharacter;
    default:
        return Operand::Kind::kCount;
    }
}

uint32_t left(const SeekableReadStream &in) {
    return uint32_t(in.size() - in.pos());
}

// A table of texts must end with a NUL, so that each text in it does.
Error readTexts(SeekableReadStream &in, std::string &out) {
    const uint32_t size = in.readUint32LE();
    if (in.err() || size > left(in))
        return Error::fail("The script's texts are cut short");
    out.resize(size);
    in.read(out.data(), size);
    if (!out.empty() && out.back() != '\0')
        return Error::fail("The script's last text has no end");
    return Error::success();
}

Error readNumbers(SeekableReadStream &in, std::vector<double> &out) {
    const uint32_t count = in.readUint32LE();
    if (in.err() || count > left(in) / 8)
        return Error::fail("The script's numbers are cut short");
    for (uint32_t n = 0; n < count; n++) {
        const uint64_t low = in.readUint32LE();
        out.push_back(std::bit_cast<double>(low | uint64_t(in.readUint32LE()) << 32));
    }
    return Error::success();
}

std::string numberText(double value) {
    std::array<char, 32> text;
    std::snprintf(text.data(), text.size(), "%.9g", value);
    return text.data();
}

// For a line of a listing: control characters as \n or \x1b.
std::string quoted(const std::string &text) {
    std::string out = "\"";
    for (const char c : text) {
        if (c == '\n') {
            out += "\\n";
        } else if (c == '\t') {
            out += "\\t";
        } else if (uint8_t(c) < 32) {
            std::array<char, 8> code;
            std::snprintf(code.data(), code.size(), "\\x%02x", unsigned(uint8_t(c)));
            out += code.data();
        } else {
            out += c;
        }
    }
    return out + "\"";
}

} // namespace

Error CompiledScript::read(const std::vector<uint8_t> &file) {
    *this = {};
    const Error result = readParts(file);
    if (result)
        *this = {};
    return result;
}

Error CompiledScript::readParts(const std::vector<uint8_t> &file) {
    MemoryReadStream in(file);
    const uint32_t version = in.readUint32LE();
    if (in.err() || version != kVersion)
        return Error::fail("Not a compiled script of version " + std::to_string(kVersion));
    if (Error err = readTexts(in, _parts.texts))
        return err;
    if (Error err = readTexts(in, _parts.functionTexts))
        return err;
    if (Error err = readNumbers(in, _parts.numbers))
        return err;
    if (Error err = readNumbers(in, _parts.functionNumbers))
        return err;

    const uint32_t codes = in.readUint32LE();
    const uint32_t marks = in.readUint32LE();
    if (in.err() || codes > left(in))
        return Error::fail("The script's code is cut short");
    _parts.code.reserve(codes);
    for (uint32_t n = 0; n < codes; n++) {
        constexpr uint8_t kLongCode = 0xff;
        const uint8_t code = in.readByte();
        _parts.code.push_back(code == kLongCode ? in.readUint32LE() : code);
    }
    if (in.err() || marks > left(in) / 8)
        return Error::fail("The script's line marks are cut short");
    for (uint32_t n = 0; n < marks; n++) {
        const uint32_t line = in.readUint32LE();
        _parts.lineMarks.push_back({line, in.readUint32LE()});
    }

    const uint32_t names = in.readUint32LE();
    for (uint32_t n = 0; n < names && !in.err(); n++) {
        const uint32_t offset = in.readUint32LE();
        const uint32_t places = in.readUint32LE();
        if (places > left(in) / 4)
            return Error::fail("The script's names are damaged");
        for (uint32_t k = 0; k < places; k++) {
            const uint32_t place = in.readUint32LE();
            if (place >= _parts.code.size())
                return Error::fail("A name of the script goes past its code");
            _parts.names[place] = offset;
        }
    }
    if (in.err())
        return Error::fail("The script's names are cut short");
    if (left(in))
        return Error::fail("The script goes on for " + std::to_string(left(in)) + " bytes past its end");
    return Error::success();
}

std::string CompiledScript::text(uint32_t offset, bool inFunction) const {
    const std::string &table = inFunction ? _parts.functionTexts : _parts.texts;
    return offset < table.size() ? std::string(table.c_str() + offset) : std::string();
}

std::string CompiledScript::nameAt(uint32_t place) const {
    const auto found = _parts.names.find(place);
    return found == _parts.names.end() ? std::string() : text(found->second, false);
}

bool CompiledScript::isNameMissing(uint32_t place) const {
    const auto found = _parts.names.find(place);
    return found != _parts.names.end() && found->second >= _parts.texts.size();
}

Error CompiledScript::takeApart(std::vector<Instruction> &out) const {
    out.clear();
    std::set<uint32_t> starts;
    std::vector<uint32_t> targets;
    const auto size = uint32_t(_parts.code.size());
    uint32_t functionEnd = 0;
    constexpr size_t kArguments = 5; // how many there are, in a function's declaration; their names follow
    for (uint32_t at = 0; at < size;) {
        const std::string where = " at " + std::to_string(at);
        if (_parts.code[at] >= kOpCount)
            return Error::fail("No operation has the code " + std::to_string(_parts.code[at]) + where);
        Instruction instruction;
        instruction.place = at;
        instruction.op = Op(_parts.code[at]);
        instruction.inFunction = at < functionEnd;
        starts.insert(at++);

        std::string kinds = kOps[size_t(instruction.op)].operands;
        for (size_t n = 0; n < kinds.size(); n++, at++) {
            if (at >= size)
                return Error::fail("The code ends within the operation" + where);
            Operand operand{kindOf(kinds[n]), _parts.code[at], {}};
            switch (operand.kind) {
            case Operand::Kind::kName:
                operand.text = nameAt(at);
                // An argument that its function doesn't use has a place in
                // the texts, past their end: the compiler left its name out.
                if (n <= kArguments && isNameMissing(at))
                    return Error::fail("The name isn't in the script" + where);
                break;
            case Operand::Kind::kText:
                operand.text = text(operand.code, instruction.inFunction);
                break;
            case Operand::Kind::kCharacter:
                operand.text = std::string(1, char(operand.code));
                break;
            case Operand::Kind::kNumber:
                if (operand.code >= numbers(instruction.inFunction).size())
                    return Error::fail("The number isn't in the script" + where);
                operand.text = numberText(numbers(instruction.inFunction)[operand.code]);
                break;
            case Operand::Kind::kPlace:
                targets.push_back(operand.code);
                break;
            case Operand::Kind::kCount:
                break;
            }
            if (instruction.op == Op::kDeclareFunction && n == kArguments) {
                if (operand.code > size - at)
                    return Error::fail("The function has more arguments than the code has room for" + where);
                kinds.append(operand.code, 'n');
            }
            instruction.operands.push_back(std::move(operand));
        }
        if (instruction.op == Op::kDeclareFunction) {
            constexpr size_t kHasBody = 3;
            constexpr size_t kEnd = 4;
            functionEnd = instruction.operands[kHasBody].code ? instruction.operands[kEnd].code : 0;
        }
        out.push_back(std::move(instruction));
    }
    for (const uint32_t target : targets)
        if (target != size && !starts.count(target))
            return Error::fail("The code goes to " + std::to_string(target) + ", where no operation starts");
    return Error::success();
}

const char *opName(Op op) {
    return kOps[size_t(op)].name;
}

std::vector<std::string> listScript(const std::vector<Instruction> &code) {
    std::vector<std::string> lines;
    for (const Instruction &instruction : code) {
        std::array<char, 16> place;
        std::snprintf(place.data(), place.size(), "%6u  ", unsigned(instruction.place));
        std::string line = place.data();
        line += instruction.inFunction ? "  " : "";
        line += opName(instruction.op);
        for (const Operand &operand : instruction.operands) {
            line += ' ';
            switch (operand.kind) {
            case Operand::Kind::kName:
                line += operand.text.empty() ? "-" : operand.text;
                break;
            case Operand::Kind::kText:
            case Operand::Kind::kCharacter:
                line += quoted(operand.text);
                break;
            case Operand::Kind::kNumber:
                line += operand.text;
                break;
            case Operand::Kind::kPlace:
                line += "@" + std::to_string(operand.code);
                break;
            case Operand::Kind::kCount:
                line += std::to_string(operand.code);
                break;
            }
        }
        lines.push_back(std::move(line));
    }
    return lines;
}

std::vector<std::string> listScript(const std::vector<Instruction> &code,
                                    const std::vector<ScriptParts::LineMark> &lineMarks) {
    std::multimap<uint32_t, uint32_t> marked; // by their places in the code
    for (const ScriptParts::LineMark &mark : lineMarks)
        marked.emplace(mark.place, mark.line);
    const std::vector<std::string> listing = listScript(code);
    std::vector<std::string> lines;
    for (size_t n = 0; n < listing.size(); n++) {
        const auto [first, last] = marked.equal_range(code[n].place);
        for (auto mark = first; mark != last; ++mark)
            lines.push_back("        line " + std::to_string(mark->second) + ":");
        lines.push_back(listing[n]);
    }
    return lines;
}

} // namespace reluva::tgb
