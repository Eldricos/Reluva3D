// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DirectX's model files (docs/common/x-files.md), as text and as binary.
//
//   reluva-tests common.unit.x_file

#include "common/x_file.h"
#include "tests/support/test.h"

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

using namespace reluva;

namespace {

using Objects = std::vector<std::shared_ptr<xfile::Object>>;

Error readText(const std::string &body, Objects &out, const std::string &header = "xof 0302txt 0032") {
    const std::string file = header + body;
    return xfile::read(reinterpret_cast<const uint8_t *>(file.data()), file.size(), out);
}

const char *const kText = R"(
# a comment
template Triangle { <3D82AB44-62DA-11cf-AB39-0020AF71E433> DWORD n; array FLOAT x[n]; [...] }
Material Red { 1.0;0;0;1;; // and another
 TextureFilename { "wall.bmp"; } }
Mesh Box-01 {
 3; 1.5;-2;3e2;, 4;5;6;, 7;8;9;;
 MeshMaterialList { 1;1;0;; {Red} }
 { Missing <3D82AB44-62DA-11cf-AB39-0020AF71E433> }
}
)";

void testText() {
    Objects objects;
    CHECK(!readText(kText, objects) && objects.size() == 2);
    if (objects.size() != 2)
        return;
    const xfile::Object &material = *objects[0];
    const xfile::Object &mesh = *objects[1];
    CHECK(material.type == "Material" && material.name == "Red" && material.numbers.size() == 4);
    const xfile::Object *texture = material.find("TextureFilename");
    CHECK(texture && texture->strings == std::vector<std::string>{"wall.bmp"});
    CHECK(mesh.name == "Box-01" && mesh.numbers.size() == 10 && mesh.numbers[2] == -2 && mesh.numbers[3] == 300);
    CHECK(mesh.parts.size() == 2 && mesh.parts[0].object->parts[0].reference);
    CHECK(mesh.parts[0].object->find("Material") == &material);
    CHECK(mesh.parts[1].reference && !mesh.parts[1].object && mesh.parts[1].name == "Missing");
}

void testDamaged() {
    Objects objects;
    CHECK(readText("Mesh { 3; 1;", objects) && readText("Mesh 3;", objects) && readText("{ }", objects));
    CHECK(readText("Mesh { \"no end }", objects));
    CHECK(readText("", objects, "xof 0302tzip0032") && readText("", objects, "xof 0302"));
    std::string deep;
    for (int i = 0; i < 1000; ++i)
        deep += "Frame { ";
    CHECK(readText(deep, objects));
    CHECK(!readText("", objects) && objects.empty());
}

// The same object with tokens of 2 and 4 bytes, and reals of 4 and 8.
void testBinary() {
    for (const int tokenBytes : {2, 4})
        for (const bool doubles : {false, true}) {
            std::string f;
            auto put = [&](const void *p, size_t n) { f.append(static_cast<const char *>(p), n); };
            auto word = [&](uint32_t v) { put(&v, 4); };
            auto token = [&](uint32_t v) { put(&v, size_t(tokenBytes)); };
            auto name = [&](uint32_t kind, const std::string &s) {
                token(kind);
                word(uint32_t(s.size()));
                f += s;
            };
            token(31); // a template
            name(1, "RGB");
            token(10);
            token(5);
            f.append(16, '\x0b');
            token(42); // FLOAT
            name(1, "r");
            token(20);
            token(11);
            name(1, "RGB");
            name(1, "blue");
            token(10);
            token(7);
            word(2);
            for (const double d : {0.5, -1.0}) {
                const auto single = float(d);
                doubles ? put(&d, 8) : put(&single, 4);
            }
            token(6);
            word(2);
            word(7);
            word(8);
            token(3);
            word(9);
            name(2, "text");
            word(20); // the string's end: 4 bytes whatever the tokens are
            token(11);
            Objects objects;
            const std::string header = doubles ? "xof 0302bin 0064" : "xof 0302bin 0032";
            CHECK(!readText(f, objects, header) && objects.size() == 1);
            if (objects.size() != 1)
                continue;
            CHECK(objects[0]->type == "RGB" && objects[0]->name == "blue");
            CHECK((objects[0]->numbers == std::vector<double>{0.5, -1, 7, 8, 9}));
            CHECK(objects[0]->strings == std::vector<std::string>{"text"});
            for (size_t cut = 1; cut < f.size(); ++cut) // whatever's missing, it's no crash
                (void)readText(f.substr(0, cut), objects, header);
        }
}

test::Case plain(const char *name, void (*fn)()) {
    return {name, [fn](const std::filesystem::path &) { fn(); }};
}

const test::Suite kSuite("common.unit.x_file",
                         {plain("text", testText), plain("damaged", testDamaged), plain("binary", testBinary)});

} // namespace
