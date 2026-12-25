// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Odyssey's unit tests: GFF files read, written and read back, and the
// files the reader turns away. The files are built here, by hand as
// docs/engines/odyssey/games/kotor/formats/gff.md lays them out, so the
// reader is checked against the page rather than against the writer.

#include "engines/odyssey/formats/gff.h"

#include "common/bytes.h"
#include "tests/support/test.h"

#include <bit>
#include <cstring>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::odyssey;

namespace {

// A file's sections, filled in by a test and laid out end to end after
// the header, in the header's order.
struct Built {
    std::string kind = "UTC ";
    std::string version = "V3.2";
    std::vector<uint32_t> structs; // type, field or field indices' offset, field count
    std::vector<uint32_t> fields;  // type, label, value
    std::vector<std::string> labels;
    std::vector<uint8_t> fieldData;
    std::vector<uint8_t> fieldIndices;
    std::vector<uint8_t> listIndices;

    void addStruct(uint32_t type, uint32_t at, uint32_t count) { structs.insert(structs.end(), {type, at, count}); }
    void addField(GFFType type, uint32_t label, uint32_t value) {
        fields.insert(fields.end(), {uint32_t(type), label, value});
    }

    std::vector<uint8_t> bytes() const {
        std::vector<uint8_t> out(kGFFHeaderSize);
        std::memcpy(out.data(), kind.data(), 4);
        std::memcpy(out.data() + 4, version.data(), 4);
        auto section = [&](int i, const std::vector<uint8_t> &data, size_t count) {
            writeLE32(out.data() + 8 + 8 * i, uint32_t(out.size()));
            writeLE32(out.data() + 12 + 8 * i, uint32_t(count));
            out.insert(out.end(), data.begin(), data.end());
        };
        section(0, words(structs), structs.size() / 3);
        section(1, words(fields), fields.size() / 3);
        std::vector<uint8_t> labelBytes(labels.size() * kGFFLabelSize, 0);
        for (size_t i = 0; i < labels.size(); ++i)
            std::memcpy(labelBytes.data() + i * kGFFLabelSize, labels[i].data(), labels[i].size());
        section(2, labelBytes, labels.size());
        section(3, fieldData, fieldData.size());
        section(4, fieldIndices, fieldIndices.size());
        section(5, listIndices, listIndices.size());
        return out;
    }

    static std::vector<uint8_t> words(const std::vector<uint32_t> &values) {
        std::vector<uint8_t> out(values.size() * 4);
        for (size_t i = 0; i < values.size(); ++i)
            writeLE32(out.data() + 4 * i, values[i]);
        return out;
    }
};

void append32(std::vector<uint8_t> &out, uint32_t v) {
    out.resize(out.size() + 4);
    writeLE32(out.data() + out.size() - 4, v);
}

void appendText(std::vector<uint8_t> &out, const std::string &text) {
    out.insert(out.end(), text.begin(), text.end());
}

// A file with a field of every type in its root, a struct and a list of
// two; its root's field indices after a gap and its list after another, as
// 30 and 15 of the game's files have them, so that offsets into either are
// read as bytes from the section's start.
Built everyType() {
    Built b;
    b.labels = {"Byte",   "Char",  "Word",   "Short",  "Dword",           "Int",       "Dword64",
                "Int64",  "Float", "Double", "String", "ResRef",          "LocString", "Void",
                "Struct", "List",  "Float4", "Float3", "ExactlySixteen!!"};
    std::vector<uint32_t> root;
    auto field = [&](GFFType type, uint32_t label, uint32_t value) {
        root.push_back(uint32_t(b.fields.size() / 3));
        b.addField(type, label, value);
    };
    auto data = [&]() { return uint32_t(b.fieldData.size()); };

    field(GFFType::kByte, 0, 200);
    field(GFFType::kChar, 1, 0xfe); // -2
    field(GFFType::kWord, 2, 60000);
    field(GFFType::kShort, 3, 0x8000); // -32768
    field(GFFType::kDword, 4, 0xfffffffe);
    field(GFFType::kInt, 5, 0xffffff85); // -123
    field(GFFType::kDword64, 6, data());
    append32(b.fieldData, 0x00000001);
    append32(b.fieldData, 0x80000000);
    field(GFFType::kInt64, 7, data());
    append32(b.fieldData, 0xfffffffe);
    append32(b.fieldData, 0xffffffff);
    field(GFFType::kFloat, 8, std::bit_cast<uint32_t>(-1.5f));
    field(GFFType::kDouble, 9, data());
    const uint64_t third = std::bit_cast<uint64_t>(1.0 / 3.0);
    append32(b.fieldData, uint32_t(third));
    append32(b.fieldData, uint32_t(third >> 32));
    field(GFFType::kString, 10, data());
    append32(b.fieldData, 5);
    appendText(b.fieldData, "a\nb\xb1z");
    field(GFFType::kResRef, 11, data());
    b.fieldData.push_back(9);
    appendText(b.fieldData, "p_bastila");
    field(GFFType::kLocString, 12, data());
    append32(b.fieldData, 8 + 8 + 5 + 8 + 3);
    append32(b.fieldData, 42);
    append32(b.fieldData, 2);
    append32(b.fieldData, 0);
    append32(b.fieldData, 5);
    appendText(b.fieldData, "Hello");
    append32(b.fieldData, 3); // French, feminine
    append32(b.fieldData, 3);
    appendText(b.fieldData, "Oui");
    field(GFFType::kVoid, 13, data());
    append32(b.fieldData, 3);
    b.fieldData.insert(b.fieldData.end(), {0x00, 0xff, 0x10});
    field(GFFType::kStruct, 14, 1);
    field(GFFType::kList, 15, 4);
    field(GFFType::kFloat4, 16, data());
    for (const float f : {0.0f, 0.0f, 0.70710677f, 0.70710677f})
        append32(b.fieldData, std::bit_cast<uint32_t>(f));
    field(GFFType::kFloat3, 17, data());
    for (const float f : {1.0f, -223.5f, 438.25f})
        append32(b.fieldData, std::bit_cast<uint32_t>(f));
    field(GFFType::kByte, 18, 1);

    // The struct's one field, and the list's two structs' fields.
    const uint32_t inStruct = uint32_t(b.fields.size() / 3);
    b.addField(GFFType::kInt, 5, 7);
    const uint32_t first = uint32_t(b.fields.size() / 3);
    b.addField(GFFType::kByte, 0, 1);
    b.addField(GFFType::kWord, 2, 2);
    const uint32_t second = uint32_t(b.fields.size() / 3);
    b.addField(GFFType::kByte, 0, 3);

    append32(b.fieldIndices, 0xdeadbeef);
    b.addStruct(kGFFRootType, 4, uint32_t(root.size()));
    for (const uint32_t i : root)
        append32(b.fieldIndices, i);
    b.addStruct(5, inStruct, 1);
    const uint32_t firstAt = uint32_t(b.fieldIndices.size());
    append32(b.fieldIndices, first);
    append32(b.fieldIndices, first + 1);
    b.addStruct(10, firstAt, 2);
    b.addStruct(11, second, 1);
    append32(b.listIndices, 0xdeadbeef);
    append32(b.listIndices, 2);
    append32(b.listIndices, 2);
    append32(b.listIndices, 3);
    return b;
}

// The same tree built in code.
GFF everyTypeInCode() {
    GFF gff("UTC ");
    GFFStruct &root = gff.root();
    root.addByte("Byte", 200);
    root.addChar("Char", -2);
    root.addWord("Word", 60000);
    root.addShort("Short", -32768);
    root.addDword("Dword", 0xfffffffe);
    root.addInt("Int", -123);
    root.addDword64("Dword64", 0x8000000000000001);
    root.addInt64("Int64", -2);
    root.addFloat("Float", -1.5f);
    root.addDouble("Double", 1.0 / 3.0);
    root.addString("String", "a\nb\xb1z");
    root.addResRef("ResRef", "p_bastila");
    root.addLocString("LocString", {42, {{0, "Hello"}, {3, "Oui"}}});
    root.addData("Void", {0x00, 0xff, 0x10});
    root.addStruct("Struct", 5).addInt("Int", 7);
    std::vector<GFFStruct> &list = root.addList("List");
    list.emplace_back(10).addByte("Byte", 1);
    list.back().addWord("Word", 2);
    list.emplace_back(11).addByte("Byte", 3);
    root.addFloat4("Float4", {0.0f, 0.0f, 0.70710677f, 0.70710677f});
    root.addFloat3("Float3", {1.0f, -223.5f, 438.25f});
    root.addByte("ExactlySixteen!!", 1);
    return gff;
}

bool failsWith(const std::vector<uint8_t> &file, const std::string &why) {
    GFF gff;
    const Error e = gff.read(file);
    if (!e) {
        std::fprintf(stderr, "read, but should have failed with \"%s\"\n", why.c_str());
        return false;
    }
    if (e.message.find(why) == std::string::npos) {
        std::fprintf(stderr, "failed with \"%s\", not \"%s\"\n", e.message.c_str(), why.c_str());
        return false;
    }
    return gff.root().fields().empty() && gff.kind().empty();
}

// A root with one field: the smallest file, for the rejects to change.
Built oneField(GFFType type, uint32_t value) {
    Built b;
    b.labels = {"X"};
    b.addStruct(kGFFRootType, 0, 1);
    b.addField(type, 0, value);
    return b;
}

void testReadEveryType() {
    GFF gff;
    const Error e = gff.read(everyType().bytes());
    CHECK(!e);
    CHECK(gff.kind() == "UTC ");
    CHECK(gff.version() == "V3.2");
    const GFFStruct &root = gff.root();
    CHECK(root.type() == kGFFRootType);
    CHECK(root.fields().size() == 19);
    CHECK(root.getInt("Byte") == 200);
    CHECK(root.getInt("Char") == -2);
    CHECK(root.getInt("Word") == 60000);
    CHECK(root.getInt("Short") == -32768);
    CHECK(root.getInt("Dword") == 0xfffffffe);
    CHECK(root.getInt("Int") == -123);
    CHECK(root.find("Dword64")->bits() == 0x8000000000000001);
    CHECK(root.getInt("Int64") == -2);
    CHECK(root.getFloat("Float") == -1.5f);
    CHECK(root.getDouble("Double") == 1.0 / 3.0);
    CHECK(root.getString("String") == "a\nb\xb1z");
    CHECK(root.getString("ResRef") == "p_bastila");
    const GFFLocString text = root.getLocString("LocString");
    CHECK(text.strRef == 42);
    CHECK(text.substrings.size() == 2);
    CHECK(text.substrings.size() == 2 && text.substrings[1].id == 3 && text.substrings[1].text == "Oui");
    CHECK(root.getData("Void") && *root.getData("Void") == std::vector<uint8_t>({0x00, 0xff, 0x10}));
    const GFFStruct *child = root.getStruct("Struct");
    CHECK(child && child->type() == 5 && child->getInt("Int") == 7);
    const std::vector<GFFStruct> &list = root.getList("List");
    CHECK(list.size() == 2);
    CHECK(list.size() == 2 && list[0].type() == 10 && list[0].getInt("Word") == 2 && list[1].getInt("Byte") == 3);
    CHECK(root.getFloat4("Float4")[3] == 0.70710677f);
    CHECK(root.getFloat3("Float3")[1] == -223.5f);
    CHECK(root.getBool("ExactlySixteen!!"));
    CHECK(root.fields().back().label() == "ExactlySixteen!!");

    CHECK(gff == everyTypeInCode());
}

// The writer's layout (gff.md, In Reluva): structs and fields numbered as a
// walk down the tree meets them, labels by first use, field indices in the
// structs' order, lists in the fields' order.
void testWriteLayout() {
    GFF gff("DLG ");
    GFFStruct &root = gff.root();
    root.addByte("A", 1);
    root.addStruct("S", 7).addString("B", "xy");
    std::vector<GFFStruct> &list = root.addList("L");
    list.emplace_back(0).addByte("C", 2);
    list.back().addByte("D", 3);
    list.emplace_back(1).addByte("C", 4);
    root.addResRef("E", "z");
    root.addList("Empty");

    std::vector<uint8_t> out;
    CHECK(!gff.write(out));
    const auto word = [&](size_t at) { return at + 4 <= out.size() ? readLE32(out.data() + at) : 0xffffffffu; };
    CHECK(std::memcmp(out.data(), "DLG V3.2", 8) == 0);
    const uint32_t structs = word(8);
    const uint32_t fields = word(16);
    const uint32_t labels = word(24);
    const uint32_t data = word(32);
    const uint32_t fieldIndices = word(40);
    const uint32_t listIndices = word(48);
    CHECK(structs == 56 && word(12) == 4);
    CHECK(fields == 56 + 4 * 12 && word(20) == 9);
    CHECK(labels == fields + 9 * 12 && word(28) == 8);
    CHECK(data == labels + 8 * 16 && word(36) == 4 + 2 + 2);
    CHECK(fieldIndices == data + 8 && word(44) == 4 * 5 + 4 * 2);
    CHECK(listIndices == fieldIndices + 28 && word(52) == 4 * 3 + 4);
    CHECK(out.size() == listIndices + 16);

    // Struct 0 the root, 1 S, 2 and 3 the list's.
    CHECK(word(structs) == kGFFRootType && word(structs + 4) == 0 && word(structs + 8) == 5);
    CHECK(word(structs + 12) == 7 && word(structs + 16) == 2 && word(structs + 20) == 1);
    CHECK(word(structs + 24) == 0 && word(structs + 28) == 20 && word(structs + 32) == 2);
    CHECK(word(structs + 36) == 1 && word(structs + 40) == 6 && word(structs + 44) == 1);
    // Fields A, S, B, L, C, D, C, E, Empty, with the labels A S B L C D E Empty.
    const uint32_t expected[9][3] = {{0, 0, 1}, {14, 1, 1}, {10, 2, 0}, {15, 3, 0}, {0, 4, 2},
                                     {0, 5, 3}, {0, 4, 4},  {11, 6, 6}, {15, 7, 12}};
    for (size_t i = 0; i < 9; ++i)
        for (size_t j = 0; j < 3; ++j)
            CHECK(word(fields + 12 * i + 4 * j) == expected[i][j]);
    CHECK(std::memcmp(out.data() + labels + 16 * 7, "Empty\0\0\0\0\0\0\0\0\0\0\0", 16) == 0);
    CHECK(std::memcmp(out.data() + data, "\x02\0\0\0xy\x01z", 8) == 0);
    const uint32_t rootFields[] = {0, 1, 3, 7, 8, 4, 5};
    for (size_t i = 0; i < 7; ++i)
        CHECK(word(fieldIndices + 4 * i) == rootFields[i]);
    const uint32_t lists[] = {2, 2, 3, 0};
    for (size_t i = 0; i < 4; ++i)
        CHECK(word(listIndices + 4 * i) == lists[i]);
}

// What's written reads back as the same tree, and writes as the same bytes
// again; the hand-built file, whose field and list indices have gaps, comes
// back without them.
void testRoundTrip() {
    const GFF built = everyTypeInCode();
    std::vector<uint8_t> first;
    CHECK(!built.write(first));
    GFF read;
    CHECK(!read.read(first));
    CHECK(read == built);
    std::vector<uint8_t> second;
    CHECK(!read.write(second));
    CHECK(second == first);

    GFF fromFile;
    const std::vector<uint8_t> file = everyType().bytes();
    CHECK(!fromFile.read(file));
    std::vector<uint8_t> written;
    CHECK(!fromFile.write(written));
    CHECK(written.size() == file.size() - 8);
    GFF again;
    CHECK(!again.read(written));
    CHECK(again == fromFile);

    // A NaN's bits, and -0's, are kept.
    GFF odd("GIT ");
    odd.root().addFloat("NaN", std::bit_cast<float>(0x7fc01234u));
    odd.root().addFloat("Zero", -0.0f);
    odd.root().addFloat3("V", {std::bit_cast<float>(0xffc00001u), -0.0f, 0.0f});
    std::vector<uint8_t> oddBytes;
    CHECK(!odd.write(oddBytes));
    GFF oddAgain;
    CHECK(!oddAgain.read(oddBytes));
    CHECK(oddAgain == odd);
    CHECK(oddAgain.root().find("NaN")->bits() == 0x7fc01234u);
    CHECK(std::bit_cast<uint32_t>(oddAgain.root().getFloat3("V")[0]) == 0xffc00001u);
    GFF zero("GIT ");
    zero.root().addFloat("Zero", 0.0f);
    CHECK(!(zero.root().fields()[0] == odd.root().fields()[1]));
}

void testGetters() {
    GFF gff("UTC ");
    GFFStruct &root = gff.root();
    root.addByte("Twice", 1);
    root.addByte("Twice", 2);
    root.addString("Tag", "bandon");
    root.addDouble("Double", 2.5);

    CHECK(root.getInt("Twice") == 1);
    CHECK(root.getInt("twice", -1) == -1);
    CHECK(root.getInt("Tag", 9) == 9);
    CHECK(root.getFloat("Double") == 2.5f);
    CHECK(root.getFloat("Tag", 4.0f) == 4.0f);
    CHECK(root.getString("Missing", "none") == "none");
    CHECK(root.getString("Twice", "none") == "none");
    CHECK(root.getLocString("Tag").strRef == kGFFNoStrRef);
    CHECK(root.getLocString("Tag").substrings.empty());
    CHECK(root.getData("Tag") == nullptr);
    CHECK(root.getStruct("Tag") == nullptr);
    CHECK(root.getList("Tag").empty());
    CHECK(root.getFloat3("Tag", {1, 2, 3})[2] == 3);
    CHECK(!root.getBool("Missing"));
    CHECK(root.getBool("Missing", true));

    GFFField &tag = *root.find("Tag");
    CHECK(!tag.setInt(1));
    CHECK(!tag.setDouble(1));
    CHECK(!tag.setFloats({}));
    CHECK(!tag.setData({}));
    CHECK(!tag.setLocString({}));
    CHECK(!tag.setBits(1));
    CHECK(tag.setString("carth"));
    CHECK(root.getString("Tag") == "carth");
    CHECK(tag.toStruct() == nullptr && tag.toList() == nullptr);
    CHECK(tag.toInt() == 0 && tag.toDouble() == 0);

    // Integers are kept to their type's width.
    GFFField &twice = root.fields()[0];
    CHECK(twice.setInt(300) && twice.toInt() == 44);
    GFFField c("C", GFFType::kChar);
    CHECK(c.setInt(200) && c.toInt() == -56 && c.bits() == 200);
    GFFField s("S", GFFType::kShort);
    CHECK(s.setBits(0xffff8000) && s.toInt() == -32768 && s.bits() == 0x8000);
    GFFField f("F", GFFType::kFloat);
    CHECK(f.setDouble(0.1) && f.toDouble() == double(0.1f));

    // A new field holds its type's zero.
    CHECK(GFFField("L", GFFType::kList).toList()->empty());
    CHECK(GFFField("S", GFFType::kStruct).toStruct()->type() == 0);
    CHECK(GFFField("R", GFFType::kResRef).toString().empty());
    CHECK(std::string(gffTypeName(GFFType::kLocString)) == "CExoLocString");
    CHECK(std::string(gffTypeName(GFFType::kFloat3)) == "FLOAT[3]");
}

void testRejectShort() {
    std::vector<uint8_t> file = oneField(GFFType::kByte, 1).bytes();
    file.resize(kGFFHeaderSize - 1);
    CHECK(failsWith(file, "too short"));
    CHECK(failsWith({}, "too short"));
}

void testRejectVersion() {
    Built b = oneField(GFFType::kByte, 1);
    b.version = "V3.3";
    CHECK(failsWith(b.bytes(), "version V3.3"));
    b.version = "V1.0";
    CHECK(failsWith(b.bytes(), "not V3.2"));
}

void testRejectSectionPastEnd() {
    std::vector<uint8_t> file = oneField(GFFType::kByte, 1).bytes();
    std::vector<uint8_t> fields = file;
    writeLE32(fields.data() + 20, 3);
    CHECK(failsWith(fields, "its fields run past the end"));
    std::vector<uint8_t> lists = file;
    writeLE32(lists.data() + 48, uint32_t(file.size() + 1));
    CHECK(failsWith(lists, "its list indices run past the end"));
    std::vector<uint8_t> huge = file;
    writeLE32(huge.data() + 12, 0xffffffff);
    CHECK(failsWith(huge, "its structs run past the end"));
    std::vector<uint8_t> none = file;
    writeLE32(none.data() + 12, 0);
    CHECK(failsWith(none, "no structs"));
}

void testRejectOffsetPastEnd() {
    CHECK(failsWith(oneField(GFFType::kString, 0).bytes(), "field 0's data runs past the field data"));
    Built length = oneField(GFFType::kString, 0);
    append32(length.fieldData, 3);
    appendText(length.fieldData, "ab");
    CHECK(failsWith(length.bytes(), "runs past the field data"));
    Built resref = oneField(GFFType::kResRef, 0);
    resref.fieldData = {16, 'a'};
    CHECK(failsWith(resref.bytes(), "runs past the field data"));
    Built float4 = oneField(GFFType::kFloat4, 0);
    float4.fieldData.resize(12);
    CHECK(failsWith(float4.bytes(), "runs past the field data"));
    Built dword64 = oneField(GFFType::kDword64, 1);
    dword64.fieldData.resize(8);
    CHECK(failsWith(dword64.bytes(), "runs past the field data"));

    Built loc = oneField(GFFType::kLocString, 0);
    append32(loc.fieldData, 8 + 8 + 4);
    append32(loc.fieldData, kGFFNoStrRef);
    append32(loc.fieldData, 1);
    append32(loc.fieldData, 0);
    append32(loc.fieldData, 5);
    appendText(loc.fieldData, "abcd");
    CHECK(failsWith(loc.bytes(), "localised strings run past its size"));
    Built locShort = oneField(GFFType::kLocString, 0);
    append32(locShort.fieldData, 4);
    append32(locShort.fieldData, 0);
    CHECK(failsWith(locShort.bytes(), "too short for its header"));

    Built list = oneField(GFFType::kList, 0);
    list.addStruct(0, 0, 0);
    append32(list.listIndices, 2);
    append32(list.listIndices, 1);
    CHECK(failsWith(list.bytes(), "list runs past the list indices"));
    Built listAt = oneField(GFFType::kList, 4);
    append32(listAt.listIndices, 0);
    CHECK(failsWith(listAt.bytes(), "list is past the list indices"));

    Built indices;
    indices.labels = {"X"};
    indices.addStruct(kGFFRootType, 4, 2);
    indices.addField(GFFType::kByte, 0, 1);
    indices.addField(GFFType::kByte, 0, 2);
    append32(indices.fieldIndices, 0);
    append32(indices.fieldIndices, 1);
    CHECK(failsWith(indices.bytes(), "field indices run past their section"));
}

void testRejectIndexOutOfRange() {
    CHECK(failsWith(oneField(GFFType::kStruct, 1).bytes(), "struct 1 is out of range"));
    Built label = oneField(GFFType::kByte, 1);
    label.fields[1] = 1;
    CHECK(failsWith(label.bytes(), "label 1 is out of range"));
    Built field = oneField(GFFType::kByte, 1);
    field.structs[1] = 1;
    CHECK(failsWith(field.bytes(), "field 1 is out of range"));
    Built list = oneField(GFFType::kList, 0);
    append32(list.listIndices, 1);
    append32(list.listIndices, 3);
    CHECK(failsWith(list.bytes(), "struct 3 is out of range"));
    CHECK(failsWith(oneField(GFFType(18), 0).bytes(), "type 18"));
}

void testRejectReachedTwice() {
    // A struct holding the root: a cycle.
    Built cycle = oneField(GFFType::kStruct, 1);
    cycle.addStruct(0, 1, 1);
    cycle.addField(GFFType::kStruct, 0, 0);
    CHECK(failsWith(cycle.bytes(), "struct 0 is reached twice"));
    // A struct in a list twice.
    Built list = oneField(GFFType::kList, 0);
    list.addStruct(0, 0xffffffff, 0);
    append32(list.listIndices, 2);
    append32(list.listIndices, 1);
    append32(list.listIndices, 1);
    CHECK(failsWith(list.bytes(), "struct 1 is reached twice"));
    // Two fields holding one struct.
    Built shared;
    shared.labels = {"A", "B"};
    shared.addStruct(kGFFRootType, 0, 2);
    shared.addStruct(0, 0, 0);
    shared.addField(GFFType::kStruct, 0, 1);
    shared.addField(GFFType::kStruct, 1, 1);
    append32(shared.fieldIndices, 0);
    append32(shared.fieldIndices, 1);
    CHECK(failsWith(shared.bytes(), "struct 1 is reached twice"));
}

void testRejectFieldReachedTwice() {
    // A struct holding one field twice.
    Built twice;
    twice.labels = {"X"};
    twice.addStruct(kGFFRootType, 0, 2);
    twice.addField(GFFType::kByte, 0, 1);
    append32(twice.fieldIndices, 0);
    append32(twice.fieldIndices, 0);
    CHECK(failsWith(twice.bytes(), "field 0 is reached twice"));
    // Two structs holding one field.
    Built owners;
    owners.labels = {"X"};
    owners.addStruct(kGFFRootType, 0, 2);
    owners.addStruct(0, 1, 1);
    owners.addField(GFFType::kStruct, 0, 1);
    owners.addField(GFFType::kByte, 0, 1);
    append32(owners.fieldIndices, 0);
    append32(owners.fieldIndices, 1);
    CHECK(failsWith(owners.bytes(), "field 1 is reached twice"));

    // Two fields with one VOID's data: so a small file can't be read as
    // copies of its data many times over.
    Built shared;
    shared.labels = {"A", "B"};
    shared.addStruct(kGFFRootType, 0, 2);
    shared.addField(GFFType::kVoid, 0, 0);
    shared.addField(GFFType::kVoid, 1, 0);
    append32(shared.fieldIndices, 0);
    append32(shared.fieldIndices, 1);
    append32(shared.fieldData, 4);
    appendText(shared.fieldData, "abcd");
    CHECK(failsWith(shared.bytes(), "more than the 8 bytes of field data"));
    // Overlapping, not the same: a CExoString in a localised string's text.
    Built overlap;
    overlap.labels = {"A", "B"};
    overlap.addStruct(kGFFRootType, 0, 2);
    overlap.addField(GFFType::kLocString, 0, 0);
    overlap.addField(GFFType::kString, 1, 16);
    append32(overlap.fieldIndices, 0);
    append32(overlap.fieldIndices, 1);
    append32(overlap.fieldData, 8 + 8 + 1);
    append32(overlap.fieldData, kGFFNoStrRef);
    append32(overlap.fieldData, 1);
    append32(overlap.fieldData, 0);
    append32(overlap.fieldData, 1); // the string's length, and the CExoString's
    appendText(overlap.fieldData, "abcd");
    CHECK(failsWith(overlap.bytes(), "so some share it"));
    // The same file with the CExoString a BYTE: the data then unshared, if
    // not all used, which is no fault.
    overlap.fields[3] = uint32_t(GFFType::kByte);
    overlap.fields[5] = 0;
    GFF fine;
    CHECK(!fine.read(overlap.bytes()));
    CHECK(fine.root().getLocString("A").substrings.size() == 1 &&
          fine.root().getLocString("A").substrings[0].text == "a");
}

// Counts and sizes of 0xffffffff, which a reader adding or multiplying in
// 32 bits would wrap past its checks, or reserve for before checking.
void testRejectHugeCounts() {
    Built fieldCount = oneField(GFFType::kByte, 1);
    fieldCount.structs[2] = 0xffffffff;
    CHECK(failsWith(fieldCount.bytes(), "field indices run past their section"));
    Built fieldsAt;
    fieldsAt.labels = {"X"};
    fieldsAt.addStruct(kGFFRootType, 0xfffffffc, 2);
    fieldsAt.addField(GFFType::kByte, 0, 1);
    append32(fieldsAt.fieldIndices, 0);
    append32(fieldsAt.fieldIndices, 0);
    CHECK(failsWith(fieldsAt.bytes(), "field indices run past their section"));

    Built listCount = oneField(GFFType::kList, 0);
    append32(listCount.listIndices, 0xffffffff);
    append32(listCount.listIndices, 0);
    CHECK(failsWith(listCount.bytes(), "list runs past the list indices"));
    Built listAt = oneField(GFFType::kList, 0xfffffffe);
    append32(listAt.listIndices, 0);
    CHECK(failsWith(listAt.bytes(), "list is past the list indices"));

    for (const GFFType type : {GFFType::kString, GFFType::kVoid, GFFType::kLocString}) {
        Built size = oneField(type, 0);
        append32(size.fieldData, 0xffffffff);
        append32(size.fieldData, 0);
        CHECK(failsWith(size.bytes(), "runs past the field data"));
    }
    for (const GFFType type : {GFFType::kDword64, GFFType::kDouble, GFFType::kFloat3, GFFType::kResRef}) {
        Built at = oneField(type, 0xffffffff);
        at.fieldData.resize(16);
        CHECK(failsWith(at.bytes(), "runs past the field data"));
    }

    Built strings = oneField(GFFType::kLocString, 0);
    append32(strings.fieldData, 8);
    append32(strings.fieldData, kGFFNoStrRef);
    append32(strings.fieldData, 0xffffffff);
    CHECK(failsWith(strings.bytes(), "localised strings run past its size"));
    Built length = oneField(GFFType::kLocString, 0);
    append32(length.fieldData, 8 + 8 + 4);
    append32(length.fieldData, kGFFNoStrRef);
    append32(length.fieldData, 1);
    append32(length.fieldData, 0);
    append32(length.fieldData, 0xffffffff);
    appendText(length.fieldData, "abcd");
    CHECK(failsWith(length.bytes(), "localised strings run past its size"));
}

// 1,025 structs, each in the one before, as deep as the reader goes: by
// struct fields, each struct claiming about a million fields, then by
// lists, each claiming about a million structs. Their indices overlap,
// and the first leads to the next struct. A reader that made room for
// each count before reading would ask for tens of GB at once: Windows,
// which commits memory as it's asked for, turns that down, though Linux
// doesn't.
void testRejectNestedCounts() {
    const uint32_t levels = kGFFDeepest + 1;
    const uint32_t claimed = 1000000;

    Built structs;
    structs.labels = {"Next"};
    for (uint32_t i = 0; i < levels; ++i) {
        structs.addStruct(i ? 0 : kGFFRootType, 4 * i, claimed - i);
        structs.addField(i + 1 < levels ? GFFType::kStruct : GFFType::kByte, 0, i + 1);
    }
    std::vector<uint32_t> fieldIndices(claimed, 0);
    for (uint32_t i = 0; i < levels; ++i)
        fieldIndices[i] = i;
    structs.fieldIndices = Built::words(fieldIndices);
    CHECK(failsWith(structs.bytes(), "field 0 is reached twice"));

    // List i is at 8 × i: its count, then its first struct. The words
    // after, which it claims too, are the next lists'.
    Built lists;
    lists.labels = {"Next"};
    for (uint32_t i = 0; i < levels; ++i) {
        lists.addStruct(i ? 0 : kGFFRootType, i, 1);
        lists.addField(i + 1 < levels ? GFFType::kList : GFFType::kByte, 0, 8 * i);
    }
    std::vector<uint32_t> listIndices(claimed, 0);
    for (uint32_t i = 0; i + 1 < levels; ++i) {
        listIndices[2 * i] = claimed - 2 * i - 1;
        listIndices[2 * i + 1] = i + 1;
    }
    lists.listIndices = Built::words(listIndices);
    CHECK(failsWith(lists.bytes(), "struct 0 is reached twice"));
}

// A good file cut short anywhere is turned away: its last section then runs
// past the end.
void testRejectTruncated() {
    const std::vector<uint8_t> file = everyType().bytes();
    for (size_t size = 0; size < file.size(); ++size) {
        GFF gff;
        const Error e = gff.read(file.data(), size);
        CHECK(e && gff.root().fields().empty());
        CHECK(size < kGFFHeaderSize ? e.message.find("too short") != std::string::npos
                                    : e.message.find("past the end") != std::string::npos);
    }
    GFF whole;
    CHECK(!whole.read(file));
}

void testRejectTooDeep() {
    // Each struct holds the next, one deeper than kGFFDeepest allows.
    Built b;
    b.labels = {"Next"};
    const uint32_t count = kGFFDeepest + 2;
    for (uint32_t i = 0; i < count; ++i) {
        b.addStruct(i ? 0 : kGFFRootType, i, i + 1 < count ? 1 : 0);
        b.addField(GFFType::kStruct, 0, i + 1);
    }
    CHECK(failsWith(b.bytes(), "nest more than 1024 deep"));

    GFF deep("UTC ");
    GFFStruct *s = &deep.root();
    for (int i = 0; i < kGFFDeepest; ++i)
        s = &s->addStruct("Next", 0);
    std::vector<uint8_t> out;
    CHECK(!deep.write(out));
    GFF deepRead;
    CHECK(!deepRead.read(out));
    s->addStruct("Next", 0);
    CHECK(deep.write(out) && out.empty());
}

void testWriteRejects() {
    std::vector<uint8_t> out;
    GFF kind("UT");
    CHECK(kind.write(out));
    CHECK(GFF().write(out));
    GFF label("UTC ");
    label.root().addByte("SeventeenLetters!", 0);
    CHECK(label.write(out) && out.empty());
    GFF resref("UTC ");
    resref.root().addResRef("R", std::string(256, 'a'));
    CHECK(resref.write(out));
    resref.root().fields()[0].setString(std::string(255, 'a'));
    CHECK(!resref.write(out));
    GFF unknown("UTC ");
    unknown.root().fields().emplace_back("T", GFFType(18));
    CHECK(unknown.write(out) && out.empty());
    GFF empty("UTC ");
    empty.root().addStruct("Empty", 3);
    CHECK(!empty.write(out));
    GFF emptyRead;
    CHECK(!emptyRead.read(out) && emptyRead == empty);
}

void testSignature() {
    const std::vector<uint8_t> file = oneField(GFFType::kByte, 1).bytes();
    CHECK(isGFF(file.data(), file.size()));
    CHECK(!isGFF(file.data(), 7));
    const uint8_t tlk[] = {'T', 'L', 'K', ' ', 'V', '3', '.', '0'};
    CHECK(!isGFF(tlk, sizeof(tlk)));
    const uint8_t lower[] = {'u', 't', 'c', ' ', 'V', '3', '.', '2'};
    CHECK(!isGFF(lower, sizeof(lower)));
}

} // namespace

static const reluva::test::Suite
    kSuite("odyssey.unit.gff",
           {
               {"read every type", [](const std::filesystem::path &) { testReadEveryType(); }},
               {"write layout", [](const std::filesystem::path &) { testWriteLayout(); }},
               {"round trip", [](const std::filesystem::path &) { testRoundTrip(); }},
               {"getters", [](const std::filesystem::path &) { testGetters(); }},
               {"reject too short", [](const std::filesystem::path &) { testRejectShort(); }},
               {"reject version", [](const std::filesystem::path &) { testRejectVersion(); }},
               {"reject section past end", [](const std::filesystem::path &) { testRejectSectionPastEnd(); }},
               {"reject offset past end", [](const std::filesystem::path &) { testRejectOffsetPastEnd(); }},
               {"reject index out of range", [](const std::filesystem::path &) { testRejectIndexOutOfRange(); }},
               {"reject struct reached twice", [](const std::filesystem::path &) { testRejectReachedTwice(); }},
               {"reject field reached twice or data shared",
                [](const std::filesystem::path &) { testRejectFieldReachedTwice(); }},
               {"reject huge counts", [](const std::filesystem::path &) { testRejectHugeCounts(); }},
               {"reject nested counts", [](const std::filesystem::path &) { testRejectNestedCounts(); }},
               {"reject truncated", [](const std::filesystem::path &) { testRejectTruncated(); }},
               {"reject too deep", [](const std::filesystem::path &) { testRejectTooDeep(); }},
               {"write rejects", [](const std::filesystem::path &) { testWriteRejects(); }},
               {"signature", [](const std::filesystem::path &) { testSignature(); }},
           });
