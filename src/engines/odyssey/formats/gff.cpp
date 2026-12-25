// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/formats/gff.h"

#include "common/bytes.h"

#include <bit>
#include <cstring>
#include <unordered_map>

namespace reluva::odyssey {

namespace {

constexpr char kVersion[] = "V3.2";
constexpr uint32_t kNoField = 0xffffffff;

const std::string kNoString;
const GFFLocString kNoLocString;
const std::vector<uint8_t> kNoData;
const std::vector<GFFStruct> kNoList;

// How many bits a type's value has: 0 for the types that aren't numbers.
int widthOf(GFFType type) {
    switch (type) {
    case GFFType::kByte:
    case GFFType::kChar:
        return 8;
    case GFFType::kWord:
    case GFFType::kShort:
        return 16;
    case GFFType::kDword:
    case GFFType::kInt:
    case GFFType::kFloat:
        return 32;
    case GFFType::kDword64:
    case GFFType::kInt64:
    case GFFType::kDouble:
        return 64;
    default:
        return 0;
    }
}

bool isSigned(GFFType type) {
    return type == GFFType::kChar || type == GFFType::kShort || type == GFFType::kInt || type == GFFType::kInt64;
}

// The bits as the field keeps them: cut to the type's width, then
// sign-extended for a signed type, so that toInt() is the value.
uint64_t keptBits(GFFType type, uint64_t bits) {
    const int width = widthOf(type);
    if (width == 64)
        return bits;
    const uint64_t mask = (uint64_t(1) << width) - 1;
    bits &= mask;
    if (isSigned(type) && (bits >> (width - 1)) != 0)
        bits |= ~mask;
    return bits;
}

std::string number(uint64_t n) {
    return std::to_string(n);
}

} // namespace

const char *gffTypeName(GFFType type) {
    switch (type) {
    case GFFType::kByte:
        return "BYTE";
    case GFFType::kChar:
        return "CHAR";
    case GFFType::kWord:
        return "WORD";
    case GFFType::kShort:
        return "SHORT";
    case GFFType::kDword:
        return "DWORD";
    case GFFType::kInt:
        return "INT";
    case GFFType::kDword64:
        return "DWORD64";
    case GFFType::kInt64:
        return "INT64";
    case GFFType::kFloat:
        return "FLOAT";
    case GFFType::kDouble:
        return "DOUBLE";
    case GFFType::kString:
        return "CExoString";
    case GFFType::kResRef:
        return "ResRef";
    case GFFType::kLocString:
        return "CExoLocString";
    case GFFType::kVoid:
        return "VOID";
    case GFFType::kStruct:
        return "Struct";
    case GFFType::kList:
        return "List";
    case GFFType::kFloat4:
        return "FLOAT[4]";
    case GFFType::kFloat3:
        return "FLOAT[3]";
    }
    return "?";
}

GFFStruct::GFFStruct(uint32_t type) : _type(type) {
}

const GFFField *GFFStruct::find(std::string_view label) const {
    for (const GFFField &field : _fields)
        if (field.label() == label)
            return &field;
    return nullptr;
}

GFFField *GFFStruct::find(std::string_view label) {
    for (GFFField &field : _fields)
        if (field.label() == label)
            return &field;
    return nullptr;
}

int64_t GFFStruct::getInt(std::string_view label, int64_t def) const {
    const GFFField *field = find(label);
    return field && field->isInteger() ? field->toInt() : def;
}

bool GFFStruct::getBool(std::string_view label, bool def) const {
    const GFFField *field = find(label);
    return field && field->isInteger() ? field->toInt() != 0 : def;
}

float GFFStruct::getFloat(std::string_view label, float def) const {
    const GFFField *field = find(label);
    if (!field)
        return def;
    if (field->type() == GFFType::kFloat)
        return std::bit_cast<float>(uint32_t(field->bits()));
    if (field->type() == GFFType::kDouble)
        return float(field->toDouble());
    return def;
}

double GFFStruct::getDouble(std::string_view label, double def) const {
    const GFFField *field = find(label);
    return field && (field->type() == GFFType::kFloat || field->type() == GFFType::kDouble) ? field->toDouble() : def;
}

std::string GFFStruct::getString(std::string_view label, std::string_view def) const {
    const GFFField *field = find(label);
    if (field && (field->type() == GFFType::kString || field->type() == GFFType::kResRef))
        return field->toString();
    return std::string(def);
}

std::array<float, 3> GFFStruct::getFloat3(std::string_view label, std::array<float, 3> def) const {
    const GFFField *field = find(label);
    if (!field || field->type() != GFFType::kFloat3)
        return def;
    const std::array<float, 4> v = field->toFloats();
    return {v[0], v[1], v[2]};
}

std::array<float, 4> GFFStruct::getFloat4(std::string_view label, std::array<float, 4> def) const {
    const GFFField *field = find(label);
    return field && field->type() == GFFType::kFloat4 ? field->toFloats() : def;
}

GFFLocString GFFStruct::getLocString(std::string_view label) const {
    const GFFField *field = find(label);
    return field ? field->toLocString() : GFFLocString();
}

const std::vector<uint8_t> *GFFStruct::getData(std::string_view label) const {
    const GFFField *field = find(label);
    return field && field->type() == GFFType::kVoid ? &field->toData() : nullptr;
}

const GFFStruct *GFFStruct::getStruct(std::string_view label) const {
    const GFFField *field = find(label);
    return field ? field->toStruct() : nullptr;
}

const std::vector<GFFStruct> &GFFStruct::getList(std::string_view label) const {
    const GFFField *field = find(label);
    const std::vector<GFFStruct> *list = field ? field->toList() : nullptr;
    return list ? *list : kNoList;
}

GFFField &GFFStruct::addByte(std::string label, uint8_t value) {
    GFFField &field = _fields.emplace_back(std::move(label), GFFType::kByte);
    field.setInt(value);
    return field;
}

GFFField &GFFStruct::addChar(std::string label, int8_t value) {
    GFFField &field = _fields.emplace_back(std::move(label), GFFType::kChar);
    field.setInt(value);
    return field;
}

GFFField &GFFStruct::addWord(std::string label, uint16_t value) {
    GFFField &field = _fields.emplace_back(std::move(label), GFFType::kWord);
    field.setInt(value);
    return field;
}

GFFField &GFFStruct::addShort(std::string label, int16_t value) {
    GFFField &field = _fields.emplace_back(std::move(label), GFFType::kShort);
    field.setInt(value);
    return field;
}

GFFField &GFFStruct::addDword(std::string label, uint32_t value) {
    GFFField &field = _fields.emplace_back(std::move(label), GFFType::kDword);
    field.setInt(value);
    return field;
}

GFFField &GFFStruct::addInt(std::string label, int32_t value) {
    GFFField &field = _fields.emplace_back(std::move(label), GFFType::kInt);
    field.setInt(value);
    return field;
}

GFFField &GFFStruct::addDword64(std::string label, uint64_t value) {
    GFFField &field = _fields.emplace_back(std::move(label), GFFType::kDword64);
    field.setBits(value);
    return field;
}

GFFField &GFFStruct::addInt64(std::string label, int64_t value) {
    GFFField &field = _fields.emplace_back(std::move(label), GFFType::kInt64);
    field.setInt(value);
    return field;
}

GFFField &GFFStruct::addFloat(std::string label, float value) {
    GFFField &field = _fields.emplace_back(std::move(label), GFFType::kFloat);
    field.setBits(std::bit_cast<uint32_t>(value));
    return field;
}

GFFField &GFFStruct::addDouble(std::string label, double value) {
    GFFField &field = _fields.emplace_back(std::move(label), GFFType::kDouble);
    field.setBits(std::bit_cast<uint64_t>(value));
    return field;
}

GFFField &GFFStruct::addString(std::string label, std::string value) {
    GFFField &field = _fields.emplace_back(std::move(label), GFFType::kString);
    field.setString(std::move(value));
    return field;
}

GFFField &GFFStruct::addResRef(std::string label, std::string value) {
    GFFField &field = _fields.emplace_back(std::move(label), GFFType::kResRef);
    field.setString(std::move(value));
    return field;
}

GFFField &GFFStruct::addLocString(std::string label, GFFLocString value) {
    GFFField &field = _fields.emplace_back(std::move(label), GFFType::kLocString);
    field.setLocString(std::move(value));
    return field;
}

GFFField &GFFStruct::addData(std::string label, std::vector<uint8_t> data) {
    GFFField &field = _fields.emplace_back(std::move(label), GFFType::kVoid);
    field.setData(std::move(data));
    return field;
}

GFFField &GFFStruct::addFloat3(std::string label, std::array<float, 3> value) {
    GFFField &field = _fields.emplace_back(std::move(label), GFFType::kFloat3);
    field.setFloats({value[0], value[1], value[2], 0.0f});
    return field;
}

GFFField &GFFStruct::addFloat4(std::string label, std::array<float, 4> value) {
    GFFField &field = _fields.emplace_back(std::move(label), GFFType::kFloat4);
    field.setFloats(value);
    return field;
}

GFFStruct &GFFStruct::addStruct(std::string label, uint32_t type) {
    GFFStruct *added = _fields.emplace_back(std::move(label), GFFType::kStruct).toStruct();
    added->setType(type);
    return *added;
}

std::vector<GFFStruct> &GFFStruct::addList(std::string label) {
    return *_fields.emplace_back(std::move(label), GFFType::kList).toList();
}

bool GFFStruct::operator==(const GFFStruct &other) const {
    return _type == other._type && _fields == other._fields;
}

GFFField::GFFField(std::string label, GFFType type) : _label(std::move(label)), _type(type) {
    switch (type) {
    case GFFType::kString:
    case GFFType::kResRef:
        _value = std::string();
        break;
    case GFFType::kLocString:
        _value = GFFLocString();
        break;
    case GFFType::kVoid:
        _value = std::vector<uint8_t>();
        break;
    case GFFType::kFloat4:
    case GFFType::kFloat3:
        _value = std::array<uint32_t, 4>{};
        break;
    case GFFType::kStruct:
        _value = std::vector<GFFStruct>(1);
        break;
    case GFFType::kList:
        _value = std::vector<GFFStruct>();
        break;
    default:
        _value = uint64_t(0);
    }
}

int64_t GFFField::toInt() const {
    return isInteger() ? int64_t(std::get<uint64_t>(_value)) : 0;
}

uint64_t GFFField::bits() const {
    const int width = widthOf(_type);
    if (width == 0)
        return 0;
    const uint64_t kept = std::get<uint64_t>(_value);
    return width == 64 ? kept : kept & ((uint64_t(1) << width) - 1);
}

double GFFField::toDouble() const {
    if (_type == GFFType::kFloat)
        return std::bit_cast<float>(uint32_t(std::get<uint64_t>(_value)));
    if (_type == GFFType::kDouble)
        return std::bit_cast<double>(std::get<uint64_t>(_value));
    return 0.0;
}

const std::string &GFFField::toString() const {
    const std::string *text = std::get_if<std::string>(&_value);
    return text ? *text : kNoString;
}

const GFFLocString &GFFField::toLocString() const {
    const GFFLocString *text = std::get_if<GFFLocString>(&_value);
    return text ? *text : kNoLocString;
}

const std::vector<uint8_t> &GFFField::toData() const {
    const std::vector<uint8_t> *data = std::get_if<std::vector<uint8_t>>(&_value);
    return data ? *data : kNoData;
}

std::array<float, 4> GFFField::toFloats() const {
    std::array<float, 4> floats{};
    if (const std::array<uint32_t, 4> *v = std::get_if<std::array<uint32_t, 4>>(&_value))
        for (size_t i = 0; i < floats.size(); ++i)
            floats[i] = std::bit_cast<float>((*v)[i]);
    return floats;
}

const GFFStruct *GFFField::toStruct() const {
    return _type == GFFType::kStruct ? &std::get<std::vector<GFFStruct>>(_value).front() : nullptr;
}

GFFStruct *GFFField::toStruct() {
    return _type == GFFType::kStruct ? &std::get<std::vector<GFFStruct>>(_value).front() : nullptr;
}

const std::vector<GFFStruct> *GFFField::toList() const {
    return _type == GFFType::kList ? &std::get<std::vector<GFFStruct>>(_value) : nullptr;
}

std::vector<GFFStruct> *GFFField::toList() {
    return _type == GFFType::kList ? &std::get<std::vector<GFFStruct>>(_value) : nullptr;
}

bool GFFField::setInt(int64_t value) {
    if (!isInteger())
        return false;
    _value = keptBits(_type, uint64_t(value));
    return true;
}

bool GFFField::setBits(uint64_t bits) {
    if (widthOf(_type) == 0)
        return false;
    _value = keptBits(_type, bits);
    return true;
}

bool GFFField::setDouble(double value) {
    if (_type == GFFType::kFloat)
        _value = uint64_t(std::bit_cast<uint32_t>(float(value)));
    else if (_type == GFFType::kDouble)
        _value = std::bit_cast<uint64_t>(value);
    else
        return false;
    return true;
}

bool GFFField::setString(std::string value) {
    if (_type != GFFType::kString && _type != GFFType::kResRef)
        return false;
    _value = std::move(value);
    return true;
}

bool GFFField::setLocString(GFFLocString value) {
    if (_type != GFFType::kLocString)
        return false;
    _value = std::move(value);
    return true;
}

bool GFFField::setData(std::vector<uint8_t> data) {
    if (_type != GFFType::kVoid)
        return false;
    _value = std::move(data);
    return true;
}

bool GFFField::setFloats(std::array<float, 4> value) {
    if (_type != GFFType::kFloat4 && _type != GFFType::kFloat3)
        return false;
    std::array<uint32_t, 4> bits{};
    const size_t count = _type == GFFType::kFloat4 ? 4 : 3;
    for (size_t i = 0; i < count; ++i)
        bits[i] = std::bit_cast<uint32_t>(value[i]);
    _value = bits;
    return true;
}

bool GFFField::operator==(const GFFField &other) const {
    return _label == other._label && _type == other._type && _value == other._value;
}

namespace {

// One of the six parts the header points to, in bytes.
struct Section {
    uint64_t offset = 0;
    uint64_t size = 0;
};

// Reads a whole file into a tree. A struct or field reached twice, and field
// data that fields share (their sizes adding up to more than the section),
// fail rather than loop or copy: in the game's files each is in the tree
// once, and a file of a megabyte could otherwise have the reader copy
// gigabytes.
class Reader {
public:
    Reader(const uint8_t *data, size_t size) : _data(data), _size(size) {}

    Error read(std::string &kind, GFFStruct &root);

private:
    Error section(const char *what, size_t header, uint64_t recordSize, Section &out) const;
    Error readStruct(uint32_t index, int depth, GFFStruct &out);
    Error readField(uint32_t index, uint32_t owner, int depth, GFFStruct &out);
    Error fieldData(uint32_t field, uint64_t offset, uint64_t size, const uint8_t *&out);

    const uint8_t *_data;
    size_t _size;
    Section _structs;
    Section _fields;
    Section _labelData;
    Section _fieldData;
    Section _fieldIndices;
    Section _listIndices;
    std::vector<std::string> _labels;
    std::vector<bool> _seen;      // by struct
    std::vector<bool> _fieldSeen; // by field
    uint64_t _dataTaken = 0;      // bytes of the field data, summed over the fields read
};

// A section from its offset and its count (of records `recordSize` bytes
// long) or, with `recordSize` 0, its size in bytes; `what` begins the error.
Error Reader::section(const char *what, size_t header, uint64_t recordSize, Section &out) const {
    out.offset = readLE32(_data + header);
    const uint64_t count = readLE32(_data + header + 4);
    out.size = recordSize ? count * recordSize : count;
    if (out.offset > _size || out.size > _size - out.offset)
        return Error::fail(std::string("its ") + what + " past the end");
    return Error::success();
}

Error Reader::read(std::string &kind, GFFStruct &root) {
    if (_size < kGFFHeaderSize)
        return Error::fail("too short for a GFF header: " + number(_size) + " bytes");
    if (std::memcmp(_data + 4, kVersion, 4) != 0)
        return Error::fail("version " + std::string(reinterpret_cast<const char *>(_data + 4), 4) + ", not V3.2");
    kind.assign(reinterpret_cast<const char *>(_data), 4);

    if (Error e = section("structs run", 8, kGFFStructSize, _structs))
        return e;
    if (Error e = section("fields run", 16, kGFFFieldSize, _fields))
        return e;
    if (Error e = section("labels run", 24, kGFFLabelSize, _labelData))
        return e;
    if (Error e = section("field data runs", 32, 0, _fieldData))
        return e;
    if (Error e = section("field indices run", 40, 0, _fieldIndices))
        return e;
    if (Error e = section("list indices run", 48, 0, _listIndices))
        return e;
    if (_structs.size == 0)
        return Error::fail("it has no structs");

    const size_t labelCount = size_t(_labelData.size / kGFFLabelSize);
    _labels.resize(labelCount);
    for (size_t i = 0; i < labelCount; ++i) {
        const char *label = reinterpret_cast<const char *>(_data + _labelData.offset + i * kGFFLabelSize);
        _labels[i].assign(label, strnlen(label, kGFFLabelSize));
    }
    _seen.assign(size_t(_structs.size / kGFFStructSize), false);
    _fieldSeen.assign(size_t(_fields.size / kGFFFieldSize), false);
    return readStruct(0, 0, root);
}

Error Reader::readStruct(uint32_t index, int depth, GFFStruct &out) {
    const uint64_t count = _structs.size / kGFFStructSize;
    if (index >= count)
        return Error::fail("struct " + number(index) + " is out of range: there are " + number(count));
    if (_seen[index])
        return Error::fail("struct " + number(index) + " is reached twice");
    if (depth > kGFFDeepest)
        return Error::fail("its structs nest more than " + number(kGFFDeepest) + " deep");
    _seen[index] = true;

    const uint8_t *p = _data + _structs.offset + uint64_t(index) * kGFFStructSize;
    out.setType(readLE32(p));
    const uint32_t at = readLE32(p + 4);
    const uint32_t fieldCount = readLE32(p + 8);
    if (fieldCount == 1)
        return readField(at, index, depth, out);
    if (fieldCount == 0)
        return Error::success();
    if (at > _fieldIndices.size || uint64_t(fieldCount) * 4 > _fieldIndices.size - at)
        return Error::fail("struct " + number(index) + "'s field indices run past their section");
    // No room is made for the count before the fields are read: structs
    // nested 1,024 deep could each claim a million fields, all at once.
    const uint8_t *indices = _data + _fieldIndices.offset + at;
    for (uint32_t i = 0; i < fieldCount; ++i)
        if (Error e = readField(readLE32(indices + 4 * i), index, depth, out))
            return e;
    return Error::success();
}

Error Reader::fieldData(uint32_t field, uint64_t offset, uint64_t size, const uint8_t *&out) {
    if (offset > _fieldData.size || size > _fieldData.size - offset)
        return Error::fail("field " + number(field) + "'s data runs past the field data");
    _dataTaken += size;
    if (_dataTaken > _fieldData.size)
        return Error::fail("the fields take more than the " + number(_fieldData.size) +
                           " bytes of field data, so some share it");
    out = _data + _fieldData.offset + offset;
    return Error::success();
}

Error Reader::readField(uint32_t index, uint32_t owner, int depth, GFFStruct &out) {
    const uint64_t count = _fields.size / kGFFFieldSize;
    if (index >= count)
        return Error::fail("struct " + number(owner) + "'s field " + number(index) + " is out of range: there are " +
                           number(count));
    if (_fieldSeen[index])
        return Error::fail("field " + number(index) + " is reached twice");
    _fieldSeen[index] = true;
    const uint8_t *p = _data + _fields.offset + uint64_t(index) * kGFFFieldSize;
    const uint32_t type = readLE32(p);
    const uint32_t label = readLE32(p + 4);
    const uint32_t value = readLE32(p + 8);
    if (label >= _labels.size())
        return Error::fail("field " + number(index) + "'s label " + number(label) + " is out of range: there are " +
                           number(_labels.size()));
    if (type > kGFFLastType)
        return Error::fail("field " + number(index) + " has type " + number(type) + ", which GFF hasn't");

    GFFField field(_labels[label], GFFType(type));
    const uint8_t *d = nullptr;
    switch (GFFType(type)) {
    case GFFType::kByte:
    case GFFType::kChar:
    case GFFType::kWord:
    case GFFType::kShort:
    case GFFType::kDword:
    case GFFType::kInt:
    case GFFType::kFloat:
        field.setBits(value);
        break;
    case GFFType::kDword64:
    case GFFType::kInt64:
    case GFFType::kDouble:
        if (Error e = fieldData(index, value, 8, d))
            return e;
        field.setBits(readLE64(d));
        break;
    case GFFType::kString:
    case GFFType::kVoid: {
        if (Error e = fieldData(index, value, 4, d))
            return e;
        const uint32_t size = readLE32(d);
        if (Error e = fieldData(index, uint64_t(value) + 4, size, d))
            return e;
        if (type == uint32_t(GFFType::kString))
            field.setString(std::string(reinterpret_cast<const char *>(d), size));
        else
            field.setData(std::vector<uint8_t>(d, d + size));
        break;
    }
    case GFFType::kResRef: {
        if (Error e = fieldData(index, value, 1, d))
            return e;
        const uint8_t size = d[0];
        if (Error e = fieldData(index, uint64_t(value) + 1, size, d))
            return e;
        field.setString(std::string(reinterpret_cast<const char *>(d), size));
        break;
    }
    case GFFType::kLocString: {
        if (Error e = fieldData(index, value, 4, d))
            return e;
        const uint32_t size = readLE32(d);
        if (Error e = fieldData(index, uint64_t(value) + 4, size, d))
            return e;
        if (size < 8)
            return Error::fail("field " + number(index) + "'s localised string is too short for its header");
        GFFLocString text;
        text.strRef = readLE32(d);
        const uint32_t strings = readLE32(d + 4);
        uint64_t at = 8;
        for (uint32_t i = 0; i < strings; ++i) {
            if (size - at < 8 || readLE32(d + at + 4) > size - at - 8)
                return Error::fail("field " + number(index) + "'s localised strings run past its size");
            GFFLocString::Substring &s = text.substrings.emplace_back();
            s.id = readLE32(d + at);
            const uint32_t length = readLE32(d + at + 4);
            s.text.assign(reinterpret_cast<const char *>(d + at + 8), length);
            at += 8 + uint64_t(length);
        }
        field.setLocString(std::move(text));
        break;
    }
    case GFFType::kStruct:
        if (Error e = readStruct(value, depth + 1, *field.toStruct()))
            return e;
        break;
    case GFFType::kList: {
        if (value > _listIndices.size || _listIndices.size - value < 4)
            return Error::fail("field " + number(index) + "'s list is past the list indices");
        const uint8_t *list = _data + _listIndices.offset + value;
        const uint32_t structs = readLE32(list);
        if (uint64_t(structs) * 4 > _listIndices.size - value - 4)
            return Error::fail("field " + number(index) + "'s list runs past the list indices");
        // As for a struct's fields, no room is made for the count first.
        std::vector<GFFStruct> &children = *field.toList();
        for (uint32_t i = 0; i < structs; ++i)
            if (Error e = readStruct(readLE32(list + 4 + 4 * i), depth + 1, children.emplace_back()))
                return e;
        break;
    }
    case GFFType::kFloat4:
    case GFFType::kFloat3: {
        const size_t floats = type == uint32_t(GFFType::kFloat4) ? 4 : 3;
        if (Error e = fieldData(index, value, floats * 4, d))
            return e;
        std::array<float, 4> v{};
        for (size_t i = 0; i < floats; ++i)
            v[i] = std::bit_cast<float>(readLE32(d + 4 * i));
        field.setFloats(v);
        break;
    }
    }
    out.fields().push_back(std::move(field));
    return Error::success();
}

// Lays a tree out in the commonest of the game's orders, a walk down the
// tree (gff.md, The order of the records): each struct and field numbered,
// and its data and indices placed, as the walk meets it.
class Writer {
public:
    Error write(const GFF &gff, std::vector<uint8_t> &out);

private:
    Error writeStruct(const GFFStruct &s, int depth, uint32_t &index);
    Error writeField(const GFFField &field, int depth, uint32_t &index);
    uint32_t labelIndex(const std::string &label);

    std::vector<uint8_t> _structs;
    std::vector<uint8_t> _fields;
    std::vector<uint8_t> _labels;
    std::vector<uint8_t> _fieldData;
    std::vector<uint8_t> _fieldIndices;
    std::vector<uint8_t> _listIndices;
    std::unordered_map<std::string, uint32_t> _labelIndices;
};

void append32(std::vector<uint8_t> &out, uint32_t v) {
    const size_t at = out.size();
    out.resize(at + 4);
    writeLE32(out.data() + at, v);
}

void appendBytes(std::vector<uint8_t> &out, const void *data, size_t size) {
    const uint8_t *bytes = static_cast<const uint8_t *>(data);
    out.insert(out.end(), bytes, bytes + size);
}

// A section's offsets have to fit the file's u32s.
bool fits(size_t size) {
    return size <= 0xffffffffu;
}

Error Writer::write(const GFF &gff, std::vector<uint8_t> &out) {
    out.clear();
    if (gff.kind().size() != 4)
        return Error::fail("its kind \"" + gff.kind() + "\" isn't four characters");
    if (gff.version().size() != 4)
        return Error::fail("its version \"" + gff.version() + "\" isn't four characters");
    uint32_t root = 0;
    if (Error e = writeStruct(gff.root(), 0, root))
        return e;

    const size_t total = kGFFHeaderSize + _structs.size() + _fields.size() + _labels.size() + _fieldData.size() +
                         _fieldIndices.size() + _listIndices.size();
    if (!fits(total))
        return Error::fail("it would pass 4 GB");
    out.resize(kGFFHeaderSize);
    std::memcpy(out.data(), gff.kind().data(), 4);
    std::memcpy(out.data() + 4, gff.version().data(), 4);
    const std::vector<uint8_t> *sections[] = {&_structs,   &_fields,       &_labels,
                                              &_fieldData, &_fieldIndices, &_listIndices};
    const size_t recordSizes[] = {kGFFStructSize, kGFFFieldSize, kGFFLabelSize, 0, 0, 0};
    out.reserve(total);
    for (size_t i = 0; i < 6; ++i) {
        const size_t size = sections[i]->size();
        writeLE32(out.data() + 8 + 8 * i, uint32_t(out.size()));
        writeLE32(out.data() + 12 + 8 * i, uint32_t(recordSizes[i] ? size / recordSizes[i] : size));
        out.insert(out.end(), sections[i]->begin(), sections[i]->end());
    }
    return Error::success();
}

uint32_t Writer::labelIndex(const std::string &label) {
    const auto [it, added] = _labelIndices.emplace(label, uint32_t(_labelIndices.size()));
    if (added) {
        const size_t at = _labels.size();
        _labels.resize(at + kGFFLabelSize, 0);
        std::memcpy(_labels.data() + at, label.data(), label.size());
    }
    return it->second;
}

Error Writer::writeStruct(const GFFStruct &s, int depth, uint32_t &index) {
    if (depth > kGFFDeepest)
        return Error::fail("its structs nest more than " + number(kGFFDeepest) + " deep");
    const std::vector<GFFField> &fields = s.fields();
    if (!fits(_structs.size() / kGFFStructSize + 1) || !fits(fields.size()))
        return Error::fail("it would pass 4 GB");
    index = uint32_t(_structs.size() / kGFFStructSize);
    append32(_structs, s.type());
    append32(_structs, kNoField); // a struct with no fields has nothing to point to (guessed)
    append32(_structs, uint32_t(fields.size()));

    size_t indicesAt = 0;
    if (fields.size() > 1) {
        indicesAt = _fieldIndices.size();
        if (!fits(indicesAt))
            return Error::fail("it would pass 4 GB");
        writeLE32(_structs.data() + size_t(index) * kGFFStructSize + 4, uint32_t(indicesAt));
        _fieldIndices.resize(indicesAt + 4 * fields.size());
    }
    for (size_t i = 0; i < fields.size(); ++i) {
        uint32_t field = 0;
        if (Error e = writeField(fields[i], depth, field))
            return e;
        if (fields.size() == 1)
            writeLE32(_structs.data() + size_t(index) * kGFFStructSize + 4, field);
        else
            writeLE32(_fieldIndices.data() + indicesAt + 4 * i, field);
    }
    return Error::success();
}

Error Writer::writeField(const GFFField &field, int depth, uint32_t &index) {
    if (field.label().size() > kGFFLabelSize)
        return Error::fail("label \"" + field.label() + "\" is longer than 16 characters");
    if (uint32_t(field.type()) > kGFFLastType)
        return Error::fail("field \"" + field.label() + "\" has type " + number(uint32_t(field.type())) +
                           ", which GFF hasn't");
    if (!fits(_fields.size() / kGFFFieldSize + 1) || !fits(_fieldData.size()) || !fits(_listIndices.size()))
        return Error::fail("it would pass 4 GB");
    index = uint32_t(_fields.size() / kGFFFieldSize);
    append32(_fields, uint32_t(field.type()));
    append32(_fields, labelIndex(field.label()));
    append32(_fields, 0);

    uint64_t value = _fieldData.size();
    switch (field.type()) {
    case GFFType::kByte:
    case GFFType::kChar:
    case GFFType::kWord:
    case GFFType::kShort:
    case GFFType::kDword:
    case GFFType::kInt:
    case GFFType::kFloat:
        value = field.bits();
        break;
    case GFFType::kDword64:
    case GFFType::kInt64:
    case GFFType::kDouble:
        append32(_fieldData, uint32_t(field.bits()));
        append32(_fieldData, uint32_t(field.bits() >> 32));
        break;
    case GFFType::kString:
        if (!fits(field.toString().size()))
            return Error::fail("field \"" + field.label() + "\" would pass 4 GB");
        append32(_fieldData, uint32_t(field.toString().size()));
        appendBytes(_fieldData, field.toString().data(), field.toString().size());
        break;
    case GFFType::kResRef:
        if (field.toString().size() > 255)
            return Error::fail("ResRef \"" + field.label() + "\" is longer than 255 characters");
        _fieldData.push_back(uint8_t(field.toString().size()));
        appendBytes(_fieldData, field.toString().data(), field.toString().size());
        break;
    case GFFType::kLocString: {
        const GFFLocString &text = field.toLocString();
        uint64_t size = 8;
        for (const GFFLocString::Substring &s : text.substrings)
            size += 8 + uint64_t(s.text.size());
        if (!fits(size) || !fits(text.substrings.size()))
            return Error::fail("field \"" + field.label() + "\" would pass 4 GB");
        append32(_fieldData, uint32_t(size));
        append32(_fieldData, text.strRef);
        append32(_fieldData, uint32_t(text.substrings.size()));
        for (const GFFLocString::Substring &s : text.substrings) {
            append32(_fieldData, s.id);
            append32(_fieldData, uint32_t(s.text.size()));
            appendBytes(_fieldData, s.text.data(), s.text.size());
        }
        break;
    }
    case GFFType::kVoid:
        if (!fits(field.toData().size()))
            return Error::fail("field \"" + field.label() + "\" would pass 4 GB");
        append32(_fieldData, uint32_t(field.toData().size()));
        appendBytes(_fieldData, field.toData().data(), field.toData().size());
        break;
    case GFFType::kStruct: {
        uint32_t child = 0;
        if (Error e = writeStruct(*field.toStruct(), depth + 1, child))
            return e;
        value = child;
        break;
    }
    case GFFType::kList: {
        const std::vector<GFFStruct> &children = *field.toList();
        value = _listIndices.size();
        if (!fits(children.size()))
            return Error::fail("field \"" + field.label() + "\" would pass 4 GB");
        append32(_listIndices, uint32_t(children.size()));
        _listIndices.resize(_listIndices.size() + 4 * children.size());
        for (size_t i = 0; i < children.size(); ++i) {
            uint32_t child = 0;
            if (Error e = writeStruct(children[i], depth + 1, child))
                return e;
            writeLE32(_listIndices.data() + value + 4 + 4 * i, child);
        }
        break;
    }
    case GFFType::kFloat4:
    case GFFType::kFloat3: {
        const std::array<float, 4> v = field.toFloats();
        const size_t floats = field.type() == GFFType::kFloat4 ? 4 : 3;
        for (size_t i = 0; i < floats; ++i)
            append32(_fieldData, std::bit_cast<uint32_t>(v[i]));
        break;
    }
    }
    writeLE32(_fields.data() + size_t(index) * kGFFFieldSize + 8, uint32_t(value));
    return Error::success();
}

} // namespace

Error GFF::read(const uint8_t *data, size_t size) {
    *this = GFF();
    std::string kind;
    GFFStruct root;
    if (Error e = Reader(data, size).read(kind, root))
        return e;
    _kind = std::move(kind);
    _root = std::move(root);
    return Error::success();
}

Error GFF::write(std::vector<uint8_t> &out) const {
    Error e = Writer().write(*this, out);
    if (e)
        out.clear();
    return e;
}

bool isGFF(const uint8_t *data, size_t size) {
    if (size < 8 || std::memcmp(data + 4, kVersion, 4) != 0)
        return false;
    for (size_t i = 0; i < 4; ++i)
        if (!((data[i] >= 'A' && data[i] <= 'Z') || (data[i] >= '0' && data[i] <= '9') || data[i] == ' '))
            return false;
    return true;
}

} // namespace reluva::odyssey
