// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/director/formats/movie_file.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::director {

/**
 * What an instruction does, by its byte; one with an operand by its
 * one-byte form, however long it is (docs/engines/director/formats/scripts.md).
 */
enum class Opcode : uint8_t {
    kReturn = 0x01,
    kPushZero = 0x03,
    kMultiply = 0x04,
    kAdd = 0x05,
    kSubtract = 0x06,
    kNegate = 0x09,
    kJoin = 0x0a,
    kLess = 0x0c,
    kAtMost = 0x0d,
    kDiffers = 0x0e,
    kEquals = 0x0f,
    kGreater = 0x10,
    kAnd = 0x12,
    kOr = 0x13,
    kNot = 0x14,
    kTakeChunk = 0x17,
    kMakeList = 0x1e,
    kMakePropertyList = 0x1f,
    kPushNumber = 0x41,
    kCommandArguments = 0x42,
    kFunctionArguments = 0x43,
    kPushLiteral = 0x44,
    kPushSymbol = 0x45,
    kPushName = 0x46,
    kPushGlobal = 0x49,
    kPushProperty = 0x4a,
    kPushParameter = 0x4b,
    kPushLocal = 0x4c,
    kSetGlobal = 0x4f,
    kSetProperty = 0x50,
    kSetParameter = 0x51,
    kSetLocal = 0x52,
    kJump = 0x53,
    kJumpBack = 0x54,
    kJumpIfFalse = 0x55,
    kCallOwn = 0x56,
    kCall = 0x57,
    kCallObject = 0x58,
    kDeleteChunk = 0x5b,
    kGetNumbered = 0x5c,
    kSetNumbered = 0x5d,
    kGetMovieProperty = 0x5f,
    kGetObjectProperty = 0x61,
    kSetObjectProperty = 0x62,
    kCopy = 0x64,
    kDrop = 0x65,
    kPushThe = 0x66,
};

/** One instruction of a handler. */
struct Instruction {
    size_t at = 0; ///< its place among the handler's bytes
    Opcode code = Opcode::kReturn;
    /** What follows it, made plain: a place in the script's or the file's lists, or a jump's target as a place. */
    int operand = 0;
};

/** A handler of a script. */
struct Handler {
    std::string name;
    std::vector<std::string> parameters;
    std::vector<std::string> locals;
    std::vector<Instruction> code;
};

/** One compiled script. */
struct Script {
    uint32_t number = 0;   ///< by which members name it, from 1
    bool isMovies = false; ///< its handlers can be called by every script
    std::vector<std::string> properties;
    std::vector<std::string> globals;
    std::vector<std::string> literals; ///< texts alone: no other kind has been seen
    std::vector<Handler> handlers;
};

/** The scripts of a movie or a cast. */
class ScriptList {
public:
    /**
     * Reads every one; a file without any has none. Whatever an instruction
     * names is there, a jump's target included: a script that asks for what
     * isn't is refused as damaged.
     */
    Error read(const MovieFile &file);

    const std::vector<Script> &scripts() const { return _scripts; }
    /** The script a member names; null if there's none. */
    const Script *find(uint32_t number) const;
    /** The names scripts use, by the numbers they have in instructions. */
    const std::vector<std::string> &names() const { return _names; }

private:
    Error readNames(std::span<const uint8_t> data);
    Error readScript(std::span<const uint8_t> data, Script &out) const;

    std::vector<std::string> _names;
    std::vector<Script> _scripts;
};

/** A handler as text: its first line, then a line for each instruction, with what it names. */
std::vector<std::string> disassemble(const ScriptList &list, const Script &script, const Handler &handler);

} // namespace reluva::director
