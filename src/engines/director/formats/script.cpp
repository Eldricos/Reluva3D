// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/formats/script.h"

#include "engines/director/formats/chunk_reader.h"

#include <algorithm>
#include <cstdio>
#include <map>

namespace reluva::director {

namespace {

constexpr size_t kHandlerRecord = 42;
constexpr int kPlaceScale = 8; // literals, parameters and locals are named by their place times this
constexpr uint32_t kMovieScript = 2;
constexpr uint32_t kTextLiteral = 1;

/** What an instruction's operand names. */
enum class Names { kNothing, kNumber, kName, kLiteral, kParameter, kLocal, kHandler, kPlace };

struct Description {
    const char *text;
    Names names = Names::kNothing;
};

const std::map<Opcode, Description> &descriptions() {
    static const std::map<Opcode, Description> kDescriptions = {
        {Opcode::kReturn, {"return"}},
        {Opcode::kPushZero, {"push 0"}},
        {Opcode::kMultiply, {"multiply"}},
        {Opcode::kAdd, {"add"}},
        {Opcode::kSubtract, {"subtract"}},
        {Opcode::kNegate, {"negate"}},
        {Opcode::kJoin, {"join"}},
        {Opcode::kLess, {"less"}},
        {Opcode::kAtMost, {"at most"}},
        {Opcode::kDiffers, {"differs"}},
        {Opcode::kEquals, {"equals"}},
        {Opcode::kGreater, {"greater"}},
        {Opcode::kAnd, {"and"}},
        {Opcode::kOr, {"or"}},
        {Opcode::kNot, {"not"}},
        {Opcode::kTakeChunk, {"take chunk"}},
        {Opcode::kMakeList, {"make list"}},
        {Opcode::kMakePropertyList, {"make property list"}},
        {Opcode::kPushNumber, {"push", Names::kNumber}},
        {Opcode::kCommandArguments, {"arguments for a command", Names::kNumber}},
        {Opcode::kFunctionArguments, {"arguments for a function", Names::kNumber}},
        {Opcode::kPushLiteral, {"push", Names::kLiteral}},
        {Opcode::kPushSymbol, {"push symbol", Names::kName}},
        {Opcode::kPushName, {"push name", Names::kName}},
        {Opcode::kPushGlobal, {"push global", Names::kName}},
        {Opcode::kPushProperty, {"push property", Names::kName}},
        {Opcode::kPushParameter, {"push parameter", Names::kParameter}},
        {Opcode::kPushLocal, {"push local", Names::kLocal}},
        {Opcode::kSetGlobal, {"set global", Names::kName}},
        {Opcode::kSetProperty, {"set property", Names::kName}},
        {Opcode::kSetParameter, {"set parameter", Names::kParameter}},
        {Opcode::kSetLocal, {"set local", Names::kLocal}},
        {Opcode::kJump, {"jump to", Names::kPlace}},
        {Opcode::kJumpBack, {"jump back to", Names::kPlace}},
        {Opcode::kJumpIfFalse, {"jump if false to", Names::kPlace}},
        {Opcode::kCallOwn, {"call own", Names::kHandler}},
        {Opcode::kCall, {"call", Names::kName}},
        {Opcode::kCallObject, {"call object", Names::kNumber}},
        {Opcode::kDeleteChunk, {"delete chunk", Names::kNumber}},
        {Opcode::kGetNumbered, {"get by number", Names::kNumber}},
        {Opcode::kSetNumbered, {"set by number", Names::kNumber}},
        {Opcode::kGetMovieProperty, {"get the movie's", Names::kName}},
        {Opcode::kGetObjectProperty, {"get its", Names::kName}},
        {Opcode::kSetObjectProperty, {"set its", Names::kName}},
        {Opcode::kCopy, {"copy", Names::kNumber}},
        {Opcode::kDrop, {"drop", Names::kNumber}},
        {Opcode::kPushThe, {"push the", Names::kName}},
    };
    return kDescriptions;
}

/** What `code` names; an instruction that isn't known has a number. */
Names namedBy(Opcode code) {
    const auto found = descriptions().find(code);
    return found == descriptions().end() ? Names::kNumber : found->second.names;
}

/** The next instruction, its jumps and its places in lists made plain. */
Instruction readInstruction(ChunkReader &reader) {
    Instruction found;
    found.at = reader.at();
    const uint8_t byte = reader.byte();
    found.code = Opcode(byte < 0x40 ? byte : 0x40 | (byte & 0x3f));
    // A number to push has a sign; the rest are counts and places.
    const bool isSigned = found.code == Opcode::kPushNumber;
    if (byte >= 0xc0)
        found.operand = reader.s32();
    else if (byte >= 0x80)
        found.operand = isSigned ? reader.s16() : reader.u16();
    else if (byte >= 0x40)
        found.operand = isSigned ? int8_t(reader.byte()) : reader.byte();
    if (found.code == Opcode::kJump || found.code == Opcode::kJumpIfFalse)
        found.operand += int(found.at);
    else if (found.code == Opcode::kJumpBack)
        found.operand = int(found.at) - found.operand;
    return found;
}

bool isPlace(const Handler &handler, int place) {
    const auto found = std::lower_bound(handler.code.begin(), handler.code.end(), place,
                                        [](const Instruction &i, int wanted) { return int(i.at) < wanted; });
    return found != handler.code.end() && int(found->at) == place;
}

/** Whether what an instruction names is there; its operand becomes the place in its list. */
bool resolve(Instruction &i, const Script &script, const Handler &handler, size_t names) {
    const auto scaled = [&i](size_t count) {
        const bool there = i.operand % kPlaceScale == 0 && size_t(i.operand / kPlaceScale) < count;
        i.operand /= kPlaceScale;
        return there;
    };
    switch (namedBy(i.code)) {
    case Names::kNothing:
    case Names::kNumber:
        return true;
    case Names::kName:
        return size_t(i.operand) < names;
    case Names::kLiteral:
        return scaled(script.literals.size());
    case Names::kParameter:
        return scaled(handler.parameters.size());
    case Names::kLocal:
        return scaled(handler.locals.size());
    case Names::kHandler:
        return size_t(i.operand) < script.handlers.size();
    case Names::kPlace:
        return isPlace(handler, i.operand);
    }
    return false;
}

} // namespace

Error ScriptList::read(const MovieFile &file) {
    _names.clear();
    _scripts.clear();
    const uint32_t list = file.find("Lctx");
    if (list == 0)
        return Error::success();
    if (Error err = readNames(file.data(file.find("Lnam"))))
        return err;
    ChunkReader reader(file.data(list));
    reader.seek(8);
    const uint32_t count = reader.u32();
    reader.seek(16);
    reader.seek(reader.u16());
    for (uint32_t number = 1; number <= count; ++number) {
        reader.skip(4);
        const int32_t chunk = reader.s32();
        reader.skip(4);
        if (reader.failed())
            return Error::fail("has a damaged list of scripts");
        if (chunk < 1)
            continue;
        Script script;
        script.number = number;
        if (uint32_t(chunk) >= file.chunks().size() || file.chunks()[uint32_t(chunk)].name != "Lscr")
            return Error::fail("has a damaged list of scripts");
        if (Error err = readScript(file.data(uint32_t(chunk)), script))
            return Error::fail("has a script that " + err.message + ", number " + std::to_string(number));
        _scripts.push_back(std::move(script));
    }
    return Error::success();
}

Error ScriptList::readNames(std::span<const uint8_t> data) {
    ChunkReader reader(data);
    reader.seek(16);
    const size_t start = reader.u16();
    const size_t count = reader.u16();
    reader.seek(start);
    for (size_t i = 0; i < count && !reader.failed(); ++i)
        _names.push_back(reader.text(reader.byte()));
    return reader.failed() ? Error::fail("has a damaged list of names") : Error::success();
}

Error ScriptList::readScript(std::span<const uint8_t> data, Script &out) const {
    const Error damaged = Error::fail("is damaged");
    // `count` names from a list of their numbers at `at`.
    const auto namesAt = [&](size_t at, size_t count, std::vector<std::string> &names) {
        ChunkReader reader(data);
        reader.seek(at);
        for (size_t i = 0; i < count && !reader.failed(); ++i) {
            const size_t name = reader.u16();
            if (name >= _names.size())
                return false;
            names.push_back(_names[name]);
        }
        return !reader.failed();
    };

    ChunkReader header(data);
    header.seek(38);
    out.isMovies = (header.u32() & kMovieScript) != 0;
    header.seek(60);
    const size_t properties = header.u16();
    const size_t propertiesAt = header.u32();
    const size_t globals = header.u16();
    const size_t globalsAt = header.u32();
    const size_t handlers = header.u16();
    const size_t handlersAt = header.u32();
    const size_t literals = header.u16();
    const size_t literalsAt = header.u32();
    header.skip(4);
    const size_t valuesAt = header.u32();
    if (header.failed() || !namesAt(propertiesAt, properties, out.properties) ||
        !namesAt(globalsAt, globals, out.globals))
        return damaged;

    ChunkReader literal(data);
    literal.seek(literalsAt);
    for (size_t i = 0; i < literals; ++i) {
        const uint32_t kind = literal.u32();
        ChunkReader value(data);
        value.seek(valuesAt);
        value.skip(literal.u32());
        const uint32_t length = value.u32();
        const std::string text = value.text(length);
        if (literal.failed() || (kind == kTextLiteral && (value.failed() || text.empty())))
            return damaged;
        if (kind != kTextLiteral)
            return Error::fail("has a literal of a kind that isn't read, " + std::to_string(kind));
        out.literals.push_back(text.substr(0, text.size() - 1)); // without the zero at its end
    }

    ChunkReader record(data);
    for (size_t i = 0; i < handlers; ++i) {
        record.seek(handlersAt + i * kHandlerRecord);
        Handler handler;
        const size_t name = record.u16();
        record.skip(2);
        const size_t codeSize = record.u32();
        const size_t codeAt = record.u32();
        const size_t parameters = record.u16();
        const size_t parametersAt = record.u32();
        const size_t locals = record.u16();
        const size_t localsAt = record.u32();
        ChunkReader reader(data);
        reader.seek(codeAt);
        ChunkReader code(reader.bytes(codeSize));
        if (record.failed() || reader.failed() || name >= _names.size() ||
            !namesAt(parametersAt, parameters, handler.parameters) || !namesAt(localsAt, locals, handler.locals))
            return damaged;
        handler.name = _names[name];
        while (code.left() > 0)
            handler.code.push_back(readInstruction(code));
        if (code.failed() || handler.code.empty() || handler.code.back().code != Opcode::kReturn)
            return damaged;
        out.handlers.push_back(std::move(handler));
    }

    for (Handler &handler : out.handlers)
        for (Instruction &i : handler.code)
            if (!resolve(i, out, handler, _names.size()))
                return damaged;
    return Error::success();
}

const Script *ScriptList::find(uint32_t number) const {
    const auto found =
        std::find_if(_scripts.begin(), _scripts.end(), [&](const Script &s) { return s.number == number; });
    return found == _scripts.end() ? nullptr : &*found;
}

std::vector<std::string> disassemble(const ScriptList &list, const Script &script, const Handler &handler) {
    std::string first = "on " + handler.name;
    for (size_t i = 0; i < handler.parameters.size(); ++i)
        first += (i ? ", " : " ") + handler.parameters[i];
    std::vector<std::string> lines = {first};
    for (const Instruction &i : handler.code) {
        const auto known = descriptions().find(i.code);
        char text[32];
        std::snprintf(text, sizeof text, "%6zu  ", i.at);
        std::string line = text;
        if (known == descriptions().end()) {
            std::snprintf(text, sizeof text, "unknown 0x%02x", unsigned(i.code));
            line += text;
        } else {
            line += known->second.text;
        }
        const auto at = size_t(i.operand);
        switch (namedBy(i.code)) {
        case Names::kNothing:
            break;
        case Names::kNumber:
        case Names::kPlace:
            line += " " + std::to_string(i.operand);
            break;
        case Names::kName:
            line += " " + list.names()[at];
            break;
        case Names::kLiteral:
            line += " \"" + script.literals[at] + "\"";
            break;
        case Names::kParameter:
            line += " " + handler.parameters[at];
            break;
        case Names::kLocal:
            line += " " + handler.locals[at];
            break;
        case Names::kHandler:
            line += " " + script.handlers[at].name;
            break;
        }
        lines.push_back(line);
    }
    return lines;
}

} // namespace reluva::director
