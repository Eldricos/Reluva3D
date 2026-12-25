// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace reluva::odyssey {

/**
 * A resource type: its number, as the archives store it, and its
 * extension. See docs/engines/odyssey/games/kotor/formats/resources.md.
 */
struct ResourceType {
    uint16_t number = 0;
    std::string_view extension; // as the program spells it: "BWM" and "XBX" are in capitals
};

/** The number the program gives an extension that isn't in its table. */
constexpr uint16_t kResourceTypeNone = 0xffff;

/** The program's table of types, in its own order: 86 numbers, 0 to 9999. */
std::span<const ResourceType> resourceTypes();

/**
 * A type number's extension ("tga" for 3), as the program's table spells
 * it; "" for a number it hasn't, kResourceTypeNone included.
 */
std::string_view resourceExtension(uint16_t type);

/**
 * An extension's type number, as the program finds it: A to Z matched
 * ignoring case; kResourceTypeNone if the table hasn't it. An extension of
 * digits alone is the number it spells, as resourceName() writes one.
 */
uint16_t resourceTypeOf(std::string_view extension);

/**
 * A resource's name in an archive: "<resref>.<extension>", and
 * "<resref>.<number>" for a type the table has no extension for
 * ("model.2002" is "model.mdl"; an unknown 4000 is "model.4000").
 */
std::string resourceName(std::string_view resref, uint16_t type);

/**
 * A name's resref and type, split at its last dot, as resourceTypeOf()
 * reads the extension.
 * @return false if it has no '.', an empty resref, or an extension
 *         that's neither in the table nor a number up to 65535.
 */
bool parseResourceName(std::string_view name, std::string &resref, uint16_t &type);

/**
 * The key the archives look a resource up by: its resref in lower case
 * (the game's names differ only in case between archives) and its type.
 */
std::string resourceKey(std::string_view resref, uint16_t type);

/** The bytes a resref takes in the archives' tables, NULs after a shorter one. */
constexpr size_t kResRefSize = 16;

/** The resref in a table's kResRefSize bytes at `p`: up to the first NUL. */
std::string readResRef(const uint8_t *p);

} // namespace reluva::odyssey
