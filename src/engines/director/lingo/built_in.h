// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/director/lingo/chunks.h"
#include "engines/director/lingo/value.h"

#include <string>
#include <vector>

namespace reluva::director {

class Interpreter;

/** Lingo's functions that need no player: of numbers, texts and lists. False if there's none of the name. */
bool callBuiltIn(Interpreter &interpreter, const std::string &name, const std::vector<Value> &arguments, Value &result);

/** Takes the eight numbers of a chunk expression off the top of a stack that has them. */
ChunkExpression popChunk(std::vector<Value> &stack);

} // namespace reluva::director
