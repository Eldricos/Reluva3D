// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DirectX's reader of .x files (docs/common/x86/dxfile.md), called as a
// program calls it.
//
//   reluva-tests common.unit.dxfile

#include "emulation/x86/directx/dxfile.h"
#include "tests/common/com_program.h"
#include "tests/support/test.h"

#include <filesystem>
#include <string>

using namespace reluva;

namespace {

constexpr uint32_t kBadValue = 0x88760353u;
constexpr uint32_t kNotFound = 0x88760357u;
constexpr uint32_t kNoMoreObjects = 0x88760367u;
const char *const kDataId = "{3d82ab44-62da-11cf-ab39-0020af71e433}";
const char *const kReferenceId = "{3d82ab45-62da-11cf-ab39-0020af71e433}";
const char *const kTypeId = "{00000001-0002-0003-0405-060708090a0b}";

const char *const kTemplates = R"(xof 0302txt 0032
template Part { <00000001-0002-0003-0405-060708090A0B> DWORD n; array FLOAT x[n]; STRING name; [...] }
)";
const char *const kModel = R"(xof 0302txt 0032
Part outer {
 2; 1.5, 2.5;; "box";
 Part inner { <10000000-0002-0003-0405-060708090A0B> 0; "in"; }
}
Part last { 1; 3;; ""; { outer } { missing } Nothing { 1; } }
)";

struct Program : test::ComProgram {
    x86::DirectXFiles files{process};
    uint32_t out = memory(4);

    uint32_t text(const std::string &s) {
        const uint32_t a = memory(uint32_t(s.size()) + 1);
        cpu.writeString(a, s, uint32_t(s.size()) + 1);
        return a;
    }
    // What a method that gives something gave; 0 if it failed.
    uint32_t got(uint32_t pointer, const std::string &method, std::vector<uint32_t> args = {}) {
        args.push_back(out);
        return call(pointer, method, args) == 0 ? cpu.read32(out) : 0;
    }
    uint32_t create() {
        uint32_t r = 1;
        CHECK(!cpu.call(process.provided("d3dxof.dll", "DirectXFileCreate"), {out}, r) && r == 0);
        return cpu.read32(out);
    }
    uint32_t open(uint32_t file, const std::string &content) {
        const uint32_t from = memory(8);
        cpu.write32(from, text(content));
        cpu.write32(from + 4, uint32_t(content.size()));
        return got(file, "CreateEnumObject", {from, 2});
    }
    std::string nameOf(uint32_t object) {
        const uint32_t size = memory(4);
        CHECK(call(object, "GetName", {0, size}) == 0);
        if (!cpu.read32(size))
            return {};
        const uint32_t buffer = memory(cpu.read32(size));
        CHECK(call(object, "GetName", {buffer, size}) == 0);
        return cpu.string(buffer);
    }
    // An object in another, as the interface asked for.
    uint32_t part(uint32_t object, const char *iid) {
        const uint32_t any = got(object, "GetNextObject");
        return any ? got(any, "QueryInterface", {guid(iid)}) : 0;
    }
};

void testObjects() {
    Program p;
    const uint32_t file = p.create();
    CHECK(p.call(file, "RegisterTemplates", {p.text(kTemplates), uint32_t(std::strlen(kTemplates))}) == 0);
    const uint32_t objects = p.open(file, kModel);
    CHECK(objects != 0);
    if (!objects)
        return;
    const uint32_t outer = p.got(objects, "GetNextDataObject");
    const uint32_t last = p.got(objects, "GetNextDataObject");
    CHECK(p.call(objects, "GetNextDataObject", {p.out}) == kNoMoreObjects && p.cpu.read32(p.out) == 0);
    CHECK(p.nameOf(outer) == "outer" && p.nameOf(last) == "last");
    CHECK(x86::ComHost::guid(p.cpu, p.got(outer, "GetType")) == kTypeId);

    const uint32_t size = p.memory(4);
    CHECK(p.call(outer, "GetData", {0, size, p.out}) == 0 && p.cpu.read32(size) == 16);
    const uint32_t data = p.cpu.read32(p.out);
    CHECK(p.cpu.read32(data) == 2 && p.cpu.read32(data + 8) == 0x40200000u); // 2.5
    CHECK(p.cpu.string(p.cpu.read32(data + 12)) == "box");
    CHECK(p.call(outer, "GetData", {p.text("x"), size, p.out}) == 0);
    CHECK(p.cpu.read32(size) == 8 && p.cpu.read32(p.out) == data + 4);
    CHECK(p.call(outer, "GetData", {p.text("y"), size, p.out}) == kBadValue);

    const uint32_t inner = p.part(outer, kDataId);
    CHECK(p.nameOf(inner) == "inner");
    const uint32_t id = p.memory(16);
    CHECK(p.call(inner, "GetId", {id}) == 0 && p.cpu.read32(id) == 0x10000000u);
    CHECK(p.call(outer, "GetId", {id}) == 0 && p.cpu.read32(id) == 0);
    CHECK(p.call(outer, "GetNextObject", {p.out}) == kNoMoreObjects);

    const uint32_t reference = p.part(last, kReferenceId);
    CHECK(p.nameOf(reference) == "outer" && p.nameOf(p.got(reference, "Resolve")) == "outer");
    CHECK(p.call(p.part(last, kReferenceId), "Resolve", {p.out}) == kNotFound);
    const uint32_t unknown = p.part(last, kDataId); // of no template
    CHECK(unknown && !p.got(unknown, "GetType") && p.call(unknown, "GetData", {0, size, p.out}) != 0);

    CHECK(p.nameOf(p.got(objects, "GetDataObjectByName", {p.text("inner")})) == "inner");
    CHECK(p.nameOf(p.got(objects, "GetDataObjectById", {p.guid("{10000000-0002-0003-0405-060708090a0b}")})) == "inner");
    CHECK(p.call(objects, "GetDataObjectByName", {p.text("none"), p.out}) == kNotFound);
}

void testRefused() {
    Program p;
    const uint32_t file = p.create();
    CHECK(!p.open(file, "no model at all, whatever it says"));
    CHECK(!p.open(file, std::string("xof 0302txt 0032") + "Part { 1;"));
    CHECK(!p.got(file, "CreateEnumObject", {p.text("C:\\none.x"), 0}));
    CHECK(!p.got(file, "CreateEnumObject", {0xfffffff0u, 2}));
    CHECK(p.call(file, "RegisterTemplates", {p.text("xof "), 4}) != 0);
}

test::Case plain(const char *name, void (*fn)()) {
    return {name, [fn](const std::filesystem::path &) { fn(); }};
}

const test::Suite kSuite("common.unit.dxfile", {plain("objects", testObjects), plain("refused", testRefused)});

} // namespace
