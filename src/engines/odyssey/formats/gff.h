// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace reluva::odyssey {

/**
 * A GFF field's type, numbered as the file numbers it, with BioWare's names
 * in its comments (docs/engines/odyssey/games/kotor/formats/gff.md).
 */
enum class GFFType : uint32_t {
    kByte = 0,       // BYTE, u8
    kChar = 1,       // CHAR, i8
    kWord = 2,       // WORD, u16
    kShort = 3,      // SHORT, i16
    kDword = 4,      // DWORD, u32
    kInt = 5,        // INT, i32
    kDword64 = 6,    // DWORD64, u64
    kInt64 = 7,      // INT64, i64
    kFloat = 8,      // FLOAT
    kDouble = 9,     // DOUBLE
    kString = 10,    // CExoString
    kResRef = 11,    // ResRef
    kLocString = 12, // CExoLocString: a GFFLocString
    kVoid = 13,      // VOID: bytes
    kStruct = 14,    // Struct
    kList = 15,      // List: structs
    kFloat4 = 16,    // four floats: in GIT files a rotation as a quaternion (inferred)
    kFloat3 = 17,    // three floats: a position or a colour
};

/** The highest type number a field may have. */
constexpr uint32_t kGFFLastType = 17;

/** A localised string's string reference when it has none. */
constexpr uint32_t kGFFNoStrRef = 0xffffffff;

/** The root struct's type, in every file of the game. */
constexpr uint32_t kGFFRootType = 0xffffffff;

/**
 * How deep structs may nest under the root, in what's read and what's
 * written: the game's files go 4 deep, and the tree is read, written and
 * freed by recursion.
 */
constexpr int kGFFDeepest = 1024;

/** BioWare's name for a type ("BYTE", "CExoLocString"); "FLOAT[4]" and "FLOAT[3]" for 16 and 17. */
const char *gffTypeName(GFFType type);

/**
 * A localised string, BioWare's CExoLocString: a reference into the string
 * table, and strings of its own, each for a language.
 */
struct GFFLocString {
    /** One of its own strings. */
    struct Substring {
        uint32_t id = 0;  // the language times 2, plus 1 for the feminine form
        std::string text; // in the language's code page: Windows-1252 for English

        /** Whether two have the same ID and text. */
        bool operator==(const Substring &) const = default;
    };

    uint32_t strRef = kGFFNoStrRef; // into dialog.tlk
    std::vector<Substring> substrings;

    /** Whether two have the same reference and the same strings in order. */
    bool operator==(const GFFLocString &) const = default;
};

class GFFField;

/**
 * A struct: a type number its writer chose, and its fields in order.
 *
 * Labels are matched exactly, case included. A struct may have two fields
 * with one label (29 of the game's conversations do); the getters take the
 * first.
 */
class GFFStruct {
public:
    /** A struct of the type given, with no fields. */
    explicit GFFStruct(uint32_t type = 0);

    /** The struct's type. */
    ///@{
    uint32_t type() const { return _type; }
    void setType(uint32_t type) { _type = type; }
    ///@}

    /** Its fields, in the file's order. */
    ///@{
    const std::vector<GFFField> &fields() const { return _fields; }
    std::vector<GFFField> &fields() { return _fields; }
    ///@}

    /** The first field with the label, or nullptr. */
    ///@{
    const GFFField *find(std::string_view label) const;
    GFFField *find(std::string_view label);
    ///@}

    /**
     * A field's value, or `def` when there's no field of that label or its
     * type doesn't hold that kind of value. getInt takes types 0 to 7 (a
     * DWORD64 over 2^63 comes back negative), getBool the same as not 0,
     * getFloat and getDouble 8 and 9, getString 10 and 11.
     */
    ///@{
    int64_t getInt(std::string_view label, int64_t def = 0) const;
    bool getBool(std::string_view label, bool def = false) const;
    float getFloat(std::string_view label, float def = 0.0f) const;
    double getDouble(std::string_view label, double def = 0.0) const;
    std::string getString(std::string_view label, std::string_view def = {}) const;
    std::array<float, 3> getFloat3(std::string_view label, std::array<float, 3> def = {}) const;
    std::array<float, 4> getFloat4(std::string_view label, std::array<float, 4> def = {}) const;
    ///@}

    /** A localised string's value, or one with no reference and no strings. */
    GFFLocString getLocString(std::string_view label) const;
    /** A VOID field's bytes, or nullptr. */
    const std::vector<uint8_t> *getData(std::string_view label) const;
    /** A Struct field's struct, or nullptr. */
    const GFFStruct *getStruct(std::string_view label) const;
    /** A List field's structs; none if there's no list of that label. */
    const std::vector<GFFStruct> &getList(std::string_view label) const;

    /**
     * Adds a field at the end, for building a tree in code. Each gives the
     * field, or the struct or list it holds, which stay where they are
     * until another field is added to this struct.
     */
    ///@{
    GFFField &addByte(std::string label, uint8_t value);
    GFFField &addChar(std::string label, int8_t value);
    GFFField &addWord(std::string label, uint16_t value);
    GFFField &addShort(std::string label, int16_t value);
    GFFField &addDword(std::string label, uint32_t value);
    GFFField &addInt(std::string label, int32_t value);
    GFFField &addDword64(std::string label, uint64_t value);
    GFFField &addInt64(std::string label, int64_t value);
    GFFField &addFloat(std::string label, float value);
    GFFField &addDouble(std::string label, double value);
    GFFField &addString(std::string label, std::string value);
    GFFField &addResRef(std::string label, std::string value);
    GFFField &addLocString(std::string label, GFFLocString value);
    GFFField &addData(std::string label, std::vector<uint8_t> data);
    GFFField &addFloat3(std::string label, std::array<float, 3> value);
    GFFField &addFloat4(std::string label, std::array<float, 4> value);
    GFFStruct &addStruct(std::string label, uint32_t type);
    std::vector<GFFStruct> &addList(std::string label);
    ///@}

    /** Whether two structs have the same type and the same fields in the same order. */
    bool operator==(const GFFStruct &other) const;

private:
    uint32_t _type = 0;
    std::vector<GFFField> _fields;
};

/**
 * A field: its label, its type and its value. Each kind of value has its
 * accessor, which gives zero or nothing for a field of another type.
 */
class GFFField {
public:
    /** A field with its type's zero: 0, "", no strings, an empty struct of type 0, an empty list. */
    GFFField(std::string label, GFFType type);

    /** Its label: up to 16 characters. */
    ///@{
    const std::string &label() const { return _label; }
    void setLabel(std::string label) { _label = std::move(label); }
    ///@}
    /** Its type. */
    GFFType type() const { return _type; }

    /** Whether its type is one of the integers, 0 to 7. */
    bool isInteger() const { return uint32_t(_type) <= uint32_t(GFFType::kInt64); }

    /** An integer's value (types 0 to 7), a DWORD64's as its bits. */
    int64_t toInt() const;
    /**
     * Types 0 to 9: the value's bits as the file stores them, as many as the
     * type has (a FLOAT's 32, a DOUBLE's 64).
     */
    uint64_t bits() const;
    /** A FLOAT's or DOUBLE's value. */
    double toDouble() const;
    /** A CExoString's or ResRef's characters. */
    const std::string &toString() const;
    /** A CExoLocString's value. */
    const GFFLocString &toLocString() const;
    /** A VOID's bytes. */
    const std::vector<uint8_t> &toData() const;
    /** Type 16's four floats, or type 17's three and a 0. */
    std::array<float, 4> toFloats() const;
    /** A Struct's struct, or nullptr. */
    ///@{
    const GFFStruct *toStruct() const;
    GFFStruct *toStruct();
    ///@}
    /** A List's structs, or nullptr. */
    ///@{
    const std::vector<GFFStruct> *toList() const;
    std::vector<GFFStruct> *toList();
    ///@}

    /**
     * Changes the value, keeping the type: setInt for types 0 to 7 (kept to
     * the type's width), setBits for 0 to 9, setDouble for 8 and 9, setString for 10 and 11,
     * setFloats for 16 and 17 (the fourth left out of 17).
     * @return False, changing nothing, if the type doesn't hold that kind of value.
     */
    ///@{
    bool setInt(int64_t value);
    bool setBits(uint64_t bits);
    bool setDouble(double value);
    bool setString(std::string value);
    bool setLocString(GFFLocString value);
    bool setData(std::vector<uint8_t> data);
    bool setFloats(std::array<float, 4> value);
    ///@}

    /**
     * Whether two fields have the same label, type and value. Floats are
     * compared by their bits, so a NaN equals itself and -0 doesn't equal 0.
     */
    bool operator==(const GFFField &other) const;

private:
    // Types 0 to 9: the value's bits, sign-extended for the signed integers,
    // a FLOAT's in the low 32. Types 16 and 17: the floats' bits, so that a
    // value is written as it was read, NaNs and all. A Struct is a list of one.
    using Value = std::variant<uint64_t, std::string, GFFLocString, std::vector<uint8_t>, std::array<uint32_t, 4>,
                               std::vector<GFFStruct>>;

    std::string _label;
    GFFType _type;
    Value _value;
};

/**
 * A GFF file: its kind, its version and its tree, read from the file's
 * bytes or built in code, and written back.
 */
class GFF {
public:
    /** An empty tree of no kind, which has to be given before it's written. */
    GFF() = default;
    /** An empty tree of the kind given ("UTC "), version V3.2. */
    explicit GFF(std::string kind) : _kind(std::move(kind)) {}

    /**
     * Reads a whole file, which it then no longer needs. Only version V3.2
     * is read.
     * @return An error naming the first thing wrong: the file too short, its
     *         version, a section or an offset past the end, an index out of
     *         range, an unknown type, a localised string too short for its
     *         header, a struct or field reached twice, fields whose data adds
     *         up to more than the field data, or structs nested too deep. The
     *         tree is then empty.
     */
    ///@{
    Error read(const uint8_t *data, size_t size);
    Error read(const std::vector<uint8_t> &data) { return read(data.data(), data.size()); }
    ///@}

    /**
     * Writes the file, its sections laid out as gff.md's "In Reluva" says.
     * @return An error, with `out` empty, if the kind or version isn't four
     *         bytes, a label is over 16, a ResRef over 255, a field's type
     *         over 17, the tree is nested too deep or the file would pass 4 GB.
     */
    Error write(std::vector<uint8_t> &out) const;

    /** The file type: the kind's three capitals and a space ("UTC "). */
    ///@{
    const std::string &kind() const { return _kind; }
    void setKind(std::string kind) { _kind = std::move(kind); }
    ///@}
    /** The version, "V3.2". */
    const std::string &version() const { return _version; }

    /** The root struct, of type kGFFRootType in the game's files. */
    ///@{
    const GFFStruct &root() const { return _root; }
    GFFStruct &root() { return _root; }
    ///@}

    /** Whether two files have the same kind, version and tree. */
    bool operator==(const GFF &other) const = default;

private:
    std::string _kind;
    std::string _version = "V3.2";
    GFFStruct _root{kGFFRootType};
};

/** Whether bytes start as a GFF file does: four characters of capitals, digits or spaces, then "V3.2". */
bool isGFF(const uint8_t *data, size_t size);

/** The header's size, and each record's, for the tests that build a file. */
///@{
constexpr size_t kGFFHeaderSize = 56;
constexpr size_t kGFFStructSize = 12;
constexpr size_t kGFFFieldSize = 12;
constexpr size_t kGFFLabelSize = 16;
///@}

} // namespace reluva::odyssey
