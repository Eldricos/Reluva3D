// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <map>
#include <string>
#include <utility>
#include <vector>

namespace reluva::terraglyph {

/** What an object in `object.ini` does: its `ID`. */
enum class ObjectKind {
    kUnknown,   // an ID the program doesn't know, or none
    kSimple,    // drawn, nothing more
    kClickable, // does something when clicked
    kExit,      // leads to another room
    kRequires,  // needs a thing held to be used
    kInventory, // can be picked up
};

/** The kind an `ID` names, in any case. */
ObjectKind objectKind(const std::string &id);
const char *objectKindName(ObjectKind kind);

/**
 * `object.ini`: what the rooms' objects do, a section an object, named as
 * the art file names it. Looked up as GetPrivateProfileString does:
 * names in any case, the first of a key given twice.
 */
class ObjectIni {
public:
    struct Section {
        std::string name;
        std::vector<std::pair<std::string, std::string>> keys; // in the file's order
    };

    /** Reads the file's text; lines that are neither a section nor a key are skipped. */
    void load(const std::string &text);

    const std::vector<Section> &sections() const { return _sections; }
    const Section *find(const std::string &section) const;
    /** A key's value, or `fallback` if it isn't there. */
    std::string get(const std::string &section, const std::string &key, const std::string &fallback = {}) const;
    ObjectKind kind(const std::string &section) const { return objectKind(get(section, "ID")); }

private:
    std::vector<Section> _sections;
    std::map<std::string, size_t> _byName; // upper-cased
};

} // namespace reluva::terraglyph
