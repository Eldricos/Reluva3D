// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/formats/ncs.h"

#include "common/bytes.h"
#include "engines/odyssey/formats/nwscript.h"

#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstring>

namespace reluva::odyssey {

namespace {

constexpr size_t kHeaderSize = 13;

bool knownType(uint8_t type) {
    return type == 0 || type == 1 || (type >= 3 && type <= 6) || (type >= 0x10 && type <= 0x13) ||
           (type >= 0x20 && type <= 0x26) || (type >= 0x30 && type <= 0x3c);
}

bool isJump(NCSOp op) {
    return op == NCSOp::kJump || op == NCSOp::kJumpSubroutine || op == NCSOp::kJumpIfZero ||
           op == NCSOp::kJumpIfNotZero;
}

std::string hex(uint32_t v) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "%08x", v);
    return buf;
}

// The bytes it needs after the opcode and type, by ncs.md's table; -1 for
// an opcode it doesn't know, or a CONST of a type with no constant.
int operandBytes(NCSOp op, uint8_t type) {
    switch (op) {
    case NCSOp::kCopyDownSP:
    case NCSOp::kCopyTopSP:
    case NCSOp::kCopyDownBP:
    case NCSOp::kCopyTopBP:
    case NCSOp::kDestruct:
        return 6;
    case NCSOp::kConst:
        return type == ncs_type::kInt || type == ncs_type::kFloat || type == ncs_type::kObject ? 4
               : type == ncs_type::kString                                                     ? 2
                                                                                               : -1;
    case NCSOp::kAction:
        return 3;
    case NCSOp::kEqual:
    case NCSOp::kNotEqual:
        return type == ncs_type::kStructures ? 2 : 0;
    case NCSOp::kMoveSP:
    case NCSOp::kJump:
    case NCSOp::kJumpSubroutine:
    case NCSOp::kJumpIfZero:
    case NCSOp::kJumpIfNotZero:
    case NCSOp::kDecrementSP:
    case NCSOp::kIncrementSP:
    case NCSOp::kDecrementBP:
    case NCSOp::kIncrementBP:
        return 4;
    case NCSOp::kStoreState:
        return 8;
    case NCSOp::kReserve:
    case NCSOp::kLogicalAnd:
    case NCSOp::kLogicalOr:
    case NCSOp::kInclusiveOr:
    case NCSOp::kExclusiveOr:
    case NCSOp::kBitwiseAnd:
    case NCSOp::kGreaterOrEqual:
    case NCSOp::kGreater:
    case NCSOp::kLess:
    case NCSOp::kLessOrEqual:
    case NCSOp::kShiftLeft:
    case NCSOp::kShiftRight:
    case NCSOp::kUnsignedShiftRight:
    case NCSOp::kAdd:
    case NCSOp::kSubtract:
    case NCSOp::kMultiply:
    case NCSOp::kDivide:
    case NCSOp::kModulus:
    case NCSOp::kNegate:
    case NCSOp::kComplement:
    case NCSOp::kStoreStateAll:
    case NCSOp::kReturn:
    case NCSOp::kNot:
    case NCSOp::kSaveBP:
    case NCSOp::kRestoreBP:
    case NCSOp::kNoOp:
        return 0;
    }
    return -1;
}

} // namespace

const char *ncsOpName(NCSOp op) {
    switch (op) {
    case NCSOp::kCopyDownSP:
        return "CPDOWNSP";
    case NCSOp::kReserve:
        return "RSADD";
    case NCSOp::kCopyTopSP:
        return "CPTOPSP";
    case NCSOp::kConst:
        return "CONST";
    case NCSOp::kAction:
        return "ACTION";
    case NCSOp::kLogicalAnd:
        return "LOGAND";
    case NCSOp::kLogicalOr:
        return "LOGOR";
    case NCSOp::kInclusiveOr:
        return "INCOR";
    case NCSOp::kExclusiveOr:
        return "EXCOR";
    case NCSOp::kBitwiseAnd:
        return "BOOLAND";
    case NCSOp::kEqual:
        return "EQUAL";
    case NCSOp::kNotEqual:
        return "NEQUAL";
    case NCSOp::kGreaterOrEqual:
        return "GEQ";
    case NCSOp::kGreater:
        return "GT";
    case NCSOp::kLess:
        return "LT";
    case NCSOp::kLessOrEqual:
        return "LEQ";
    case NCSOp::kShiftLeft:
        return "SHLEFT";
    case NCSOp::kShiftRight:
        return "SHRIGHT";
    case NCSOp::kUnsignedShiftRight:
        return "USHRIGHT";
    case NCSOp::kAdd:
        return "ADD";
    case NCSOp::kSubtract:
        return "SUB";
    case NCSOp::kMultiply:
        return "MUL";
    case NCSOp::kDivide:
        return "DIV";
    case NCSOp::kModulus:
        return "MOD";
    case NCSOp::kNegate:
        return "NEG";
    case NCSOp::kComplement:
        return "COMP";
    case NCSOp::kMoveSP:
        return "MOVSP";
    case NCSOp::kStoreStateAll:
        return "STORE_STATEALL";
    case NCSOp::kJump:
        return "JMP";
    case NCSOp::kJumpSubroutine:
        return "JSR";
    case NCSOp::kJumpIfZero:
        return "JZ";
    case NCSOp::kReturn:
        return "RETN";
    case NCSOp::kDestruct:
        return "DESTRUCT";
    case NCSOp::kNot:
        return "NOT";
    case NCSOp::kDecrementSP:
        return "DECISP";
    case NCSOp::kIncrementSP:
        return "INCISP";
    case NCSOp::kJumpIfNotZero:
        return "JNZ";
    case NCSOp::kCopyDownBP:
        return "CPDOWNBP";
    case NCSOp::kCopyTopBP:
        return "CPTOPBP";
    case NCSOp::kDecrementBP:
        return "DECIBP";
    case NCSOp::kIncrementBP:
        return "INCIBP";
    case NCSOp::kSaveBP:
        return "SAVEBP";
    case NCSOp::kRestoreBP:
        return "RESTOREBP";
    case NCSOp::kStoreState:
        return "STORE_STATE";
    case NCSOp::kNoOp:
        return "NOP";
    }
    return "?";
}

Error NCSScript::parse(const std::vector<uint8_t> &data) {
    _instructions.clear();
    _bytes.clear();
    _sizeField = 0;
    if (data.size() < kHeaderSize || std::memcmp(data.data(), "NCS V1.0", 8) != 0)
        return Error::fail("not a compiled script: no NCS V1.0 signature");
    // Byte 8, 0x42 in every script, isn't an instruction: it's passed over.
    _sizeField = readBE32(&data[9]);
    std::vector<NCSInstruction> out;
    for (size_t at = kHeaderSize; at < data.size();) {
        if (data.size() - at < 2)
            return Error::fail("an instruction at " + hex(uint32_t(at)) + " runs past the end");
        NCSInstruction in;
        in.at = uint32_t(at);
        in.op = NCSOp(data[at]);
        in.type = data[at + 1];
        const int bytes = operandBytes(in.op, in.type);
        if (bytes < 0)
            return Error::fail("opcode " + std::to_string(data[at]) + " type " + std::to_string(in.type) + " at " +
                               hex(in.at) + " isn't known");
        // STORE_STATE's type is a distance, not a type.
        if (in.op != NCSOp::kStoreState && !knownType(in.type))
            return Error::fail("type " + std::to_string(in.type) + " at " + hex(in.at) + " isn't known");
        if (data.size() - at - 2 < size_t(bytes))
            return Error::fail(std::string(ncsOpName(in.op)) + " at " + hex(in.at) + " runs past the end");
        const uint8_t *p = &data[at + 2];
        size_t size = 2 + size_t(bytes);
        switch (in.op) {
        case NCSOp::kCopyDownSP:
        case NCSOp::kCopyTopSP:
        case NCSOp::kCopyDownBP:
        case NCSOp::kCopyTopBP:
            in.value = int32_t(readBE32(p));
            in.count = readBE16(p + 4);
            break;
        case NCSOp::kDestruct:
            in.value = readBE16(p);
            in.count = readBE16(p + 2);
            in.kept = readBE16(p + 4);
            break;
        case NCSOp::kConst:
            if (in.type == ncs_type::kString) {
                const size_t length = readBE16(p);
                if (data.size() - at - 4 < length)
                    return Error::fail("the string at " + hex(in.at) + " runs past the end");
                in.text.assign(reinterpret_cast<const char *>(p + 2), length);
                size += length;
            } else if (in.type == ncs_type::kFloat) {
                in.real = std::bit_cast<float>(readBE32(p));
            } else {
                in.value = int32_t(readBE32(p));
            }
            break;
        case NCSOp::kAction:
            in.value = readBE16(p);
            in.count = p[2];
            break;
        case NCSOp::kEqual:
        case NCSOp::kNotEqual:
            if (bytes)
                in.count = readBE16(p);
            break;
        case NCSOp::kStoreState:
            in.value = int32_t(readBE32(p));
            in.count = int32_t(readBE32(p + 4));
            break;
        default:
            if (bytes == 4)
                in.value = int32_t(readBE32(p));
            break;
        }
        in.size = uint32_t(size);
        at += size;
        out.push_back(std::move(in));
    }
    _instructions = std::move(out);
    _bytes = data;
    for (const NCSInstruction &in : _instructions)
        if (isJump(in.op) && indexAt(uint32_t(int64_t(in.at) + in.value)) < 0) {
            const uint32_t at = in.at;
            _instructions.clear();
            _bytes.clear();
            return Error::fail(std::string("the jump at ") + hex(at) + " doesn't land on an instruction");
        }
    return Error::success();
}

int NCSScript::indexAt(uint32_t at) const {
    const auto it = std::lower_bound(_instructions.begin(), _instructions.end(), at,
                                     [](const NCSInstruction &in, uint32_t a) { return in.at < a; });
    return it != _instructions.end() && it->at == at ? int(it - _instructions.begin()) : -1;
}

std::string disassemble(const NCSScript &script, const NWScript *routines) {
    std::string out;
    char buf[64];
    for (const NCSInstruction &in : script.instructions()) {
        std::snprintf(buf, sizeof buf, "%08x  %-14s %02x", in.at, ncsOpName(in.op), in.type);
        out += buf;
        switch (in.op) {
        case NCSOp::kCopyDownSP:
        case NCSOp::kCopyTopSP:
        case NCSOp::kCopyDownBP:
        case NCSOp::kCopyTopBP:
            out += "  " + std::to_string(in.value) + ", " + std::to_string(in.count);
            break;
        case NCSOp::kDestruct:
            out += "  " + std::to_string(in.value) + ", " + std::to_string(in.count) + ", " + std::to_string(in.kept);
            break;
        case NCSOp::kConst:
            if (in.type == ncs_type::kString) {
                out += "  \"";
                for (const char c : in.text)
                    if (c == '"' || c == '\\') {
                        out += '\\';
                        out += c;
                    } else if (static_cast<unsigned char>(c) < 0x20) {
                        std::snprintf(buf, sizeof buf, "\\x%02x", static_cast<unsigned char>(c));
                        out += buf;
                    } else {
                        out += c;
                    }
                out += '"';
            } else if (in.type == ncs_type::kFloat) {
                std::snprintf(buf, sizeof buf, "  %.9g", double(in.real));
                out += buf;
            } else {
                out += "  " + std::to_string(in.value);
            }
            break;
        case NCSOp::kAction: {
            out += "  " + std::to_string(in.value);
            const NWScriptRoutine *r = routines ? routines->routine(size_t(in.value)) : nullptr;
            if (r)
                out += " " + r->name;
            out += ", " + std::to_string(in.count) + (in.count == 1 ? " argument" : " arguments");
            break;
        }
        case NCSOp::kEqual:
        case NCSOp::kNotEqual:
            if (in.type == ncs_type::kStructures)
                out += "  " + std::to_string(in.count);
            break;
        case NCSOp::kJump:
        case NCSOp::kJumpSubroutine:
        case NCSOp::kJumpIfZero:
        case NCSOp::kJumpIfNotZero:
            out += "  " + std::to_string(in.value) + " -> " + hex(uint32_t(int64_t(in.at) + in.value));
            break;
        case NCSOp::kStoreState:
            out += "  " + std::to_string(in.value) + ", " + std::to_string(in.count);
            break;
        case NCSOp::kMoveSP:
        case NCSOp::kDecrementSP:
        case NCSOp::kIncrementSP:
        case NCSOp::kDecrementBP:
        case NCSOp::kIncrementBP:
            out += "  " + std::to_string(in.value);
            break;
        default:
            break;
        }
        out += '\n';
    }
    return out;
}

} // namespace reluva::odyssey
