// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>

// The numbers of the script language's libraries, as
// docs/engines/gamepp/systems/scripts.md describes them.
namespace reluva::gamepp {

/** The libraries a part of an expression can belong to: what the part is. */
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
    kSystemVariable = 0x2c,
    kEnum = 0x2d,
    kMessageArgument = 0x39, // and, as a line's, a message sent
};
/** The language's own lines. */
enum : uint32_t {
    kState = 0x3a,
    kRun = 0x3b, ///< A thread, and as a line's what starts threads and objects.
    kNoop = 0x80,
    kComment = 0x81,
    kAssert = 0x82,
    kCallParent = 0x83,
    kStop = 0x84,
    kSet = 0x85,
    kAnd = 0x88,
    kOr = 0x89,
    kWaitForever = 0x8b,
    kWait = 0x8c,
    kWaitIf = 0x8d,
    kIf = 0x9c,
    kElse = 0x9d,
    kElseIf = 0x9e,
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
/** The types of data, whose libraries have commands too. */
enum : uint32_t {
    kFirstType = 0x180, ///< The libraries from here on are types, and commands.
    kString = 0x180,
    kVector = 0x181,
    kMatrix = 0x182,
    kTransformation = 0x183,
    kPoint = 0x186,
    kSize = 0x187,
    kRect = 0x18e,
    kColor = 0x198,
    kObjectList = 0x1a7,
    kFlagValue = 0x1aa,
    kTemplateFlags = 0x1ab,
    kPosition = 0x1ae,
    kSky = 0x1bc,
    kWeather = 0x1be,
    kLand = 0x1c4,
    kMovement = 0x1c8,
    kUnitMove = 0x1c9,
    kEmitter = 0x1ca,
    kUnitList = 0x1cb,
    kTreeList = 0x1cc,
    kSystem = 0x380,
    kNetwork = 0x3a8, ///< Not a type; games between players.
    kBool = 0x200,
    kChar = 0x203,
    kInt = 0x208,
    kFloat = 0x20d,
    kAngle = 0x212,
    kObjectID = 0x230,
    kTemplateID = 0x235,
};

} // namespace reluva::gamepp
