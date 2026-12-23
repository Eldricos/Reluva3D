// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#pragma once
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace reluva::metadata {
/** A game's facts (developer, genre, ...), by key. */
using Record = std::map<std::string, std::string>;
/** Parse a single flat [game] record. Invalid records return an empty map. */
Record parse(const std::string &text);
/** Check required descriptive fields and known compatibility values. */
bool valid(const Record &record);
/** Return compiled metadata, including regional aliases. */
Record lookup(const std::string &engine, const std::string &id);
/** The engine and game id of every compiled record. */
std::vector<std::pair<std::string, std::string>> games();
/** Validate every compiled record and report invalid record identifiers. */
std::string invalidRecords();
} // namespace reluva::metadata
