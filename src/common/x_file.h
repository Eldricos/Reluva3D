// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// DirectX's model files (.x), as text or binary: their objects, each with
// its numbers, strings and what's in it, from the DirectX 5 documentation's
// description. See docs/common/x-files.md.

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace reluva::xfile {

/** A data object: a Mesh, a Frame, a Material... */
struct Object {
    /** One in it, or a reference to one: `object` null if nothing before it in the file has the name. */
    struct Part {
        std::shared_ptr<Object> object;
        std::string name;
        bool reference = false;
    };
    std::string type;            // its template's name
    std::string name;            // empty for one without
    std::string id;              // its own UUID, as "{3d82ab44-62da-11cf-ab39-0020af71e433}"; empty for one without
    std::vector<double> numbers; // its members' in order, whatever their types, the arrays' counts among them
    std::vector<std::string> strings;
    std::vector<Part> parts;

    /** The first in it of a type, by reference or not; null if there's none. */
    const Object *find(const std::string &partType) const;
};

/** A template: what the members of the objects of it are. */
struct Template {
    struct Member {
        std::string type; // "DWORD", "FLOAT"..., or another template's name
        std::string name;
        std::vector<std::string> sizes; // an array's, each a number or an earlier member's name
    };
    std::string name;
    std::string id; // as an object's
    std::vector<Member> members;
};

/**
 * Reads a whole file's objects, those not in another. Templates are passed
 * over: the objects are read by their form alone, so files that define
 * their own read too, and ones careless of their commas and semicolons.
 * @return An error for a compressed file, or one that isn't whole.
 */
Error read(const uint8_t *data, size_t size, std::vector<std::shared_ptr<Object>> &objects,
           std::vector<Template> *templates = nullptr);

/** An object's members as a program's structure has them: one after another with nothing between, as in C. */
struct Layout {
    std::vector<uint8_t> bytes;
    std::vector<std::pair<size_t, std::string>> strings;      // where in the bytes a pointer to each goes
    std::map<std::string, std::pair<size_t, size_t>> members; // each of its own members' place and size
};

/** Lays out an object of a template, which others may be in. Fails if it has too little, or a template isn't there. */
Error layOut(const Object &object, const Template &of, const std::vector<Template> &templates, Layout &out);

/** Writes a file, object by object. Text needs every member's separators given; binary leaves them out. */
class Writer {
public:
    explicit Writer(bool binary);
    /** Templates' definitions, as text has them, before the objects of them. */
    void templates(const std::string &text);
    /** Starts an object, in the one begun last if that hasn't ended. A name's characters no name can have become _. */
    void begin(const std::string &type, const std::string &name = "");
    /** Ends the object begun last. */
    void end();
    /** A member, and in text what comes after it: "," or ";", and as many as there are. */
    ///@{
    void whole(uint32_t v, const char *after);
    void real(float v, const char *after);
    void string(const std::string &v);
    ///@}
    /** What's been written. */
    std::vector<uint8_t> finish();

private:
    bool _binary;
    std::string _out;
    // Binary lists of the numbers since the last thing that wasn't one.
    std::vector<uint32_t> _wholes;
    std::vector<uint32_t> _reals;
    void token(uint16_t t);
    void put32(uint32_t v);
    void put(uint16_t t, const std::string &s);
    void list(uint16_t t, std::vector<uint32_t> &values);
    void lists();
};

} // namespace reluva::xfile
