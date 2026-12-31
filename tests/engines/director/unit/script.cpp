// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Director's unit tests: Lingo's bytecode, read and as text.

#include "engines/director/formats/script.h"

#include "tests/engines/director/movie_writer.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

using namespace reluva;
using director::test::Bytes;
using director::test::kFirstMade;

namespace {

/** A file with these scripts and nothing else, read. */
Error readScripts(const std::filesystem::path &tmp, const std::vector<std::string> &names,
                  const std::vector<Bytes> &scripts, director::ScriptList &out) {
    test::writeFile(tmp / "a.cxt",
                    director::test::makeMovieFile("MC95", director::test::makeScripts(kFirstMade, names, scripts)));
    director::MovieFile file;
    if (Error err = file.open(tmp / "a.cxt"))
        return err;
    return out.read(file);
}

void testScript(const std::filesystem::path &tmp) {
    const std::vector<std::string> names = {"add", "a", "total", "sum", "go", "other"};
    const Bytes code = {
        0x4b, 0,          // 0: the parameter
        0x55, 14,         // 2: to 16 if it's false
        0x81, 0xff, 0xfe, // 4: -2, in two bytes
        0x41, 0xff,       // 7: -1, in one
        0x05,             // 9
        0x4f, 2,          // 10
        0x44, 8,          // 12: the second literal
        0x52, 0,          // 14
        0x54, 16,         // 16: back to the start
        0x56, 1,          // 18
        0x42, 0,          // 20
        0x97, 0,    4,    // 22: in two bytes
        0x2a,             // 25: not known
        0x01,
    };
    const Bytes script =
        director::test::makeScript({{0, {1}, {3}, code}, {5, {}, {}, {0x01}}}, {"one", "two"}, {3}, {2});
    director::ScriptList list;
    CHECK(!readScripts(tmp, names, {script, director::test::makeScript({})}, list));
    CHECK(list.scripts().size() == 2 && !list.find(1) && list.find(2) && list.find(3) && !list.find(4));
    const director::Script *read = list.find(2);
    if (!read || read->handlers.size() != 2)
        return test::fail("the script isn't found");
    CHECK(read->isMovies && read->properties == std::vector<std::string>({"sum"}) &&
          read->globals == std::vector<std::string>({"total"}) && read->literals.at(1) == "two");
    const std::vector<std::string> expected = {
        "on add a",
        "     0  push parameter a",
        "     2  jump if false to 16",
        "     4  push -2",
        "     7  push -1",
        "     9  add",
        "    10  set global total",
        "    12  push \"two\"",
        "    14  set local sum",
        "    16  jump back to 0",
        "    18  call own other",
        "    20  arguments for a command 0",
        "    22  call go",
        "    25  unknown 0x2a 0",
        "    26  return",
    };
    CHECK(director::disassemble(list, *read, read->handlers[0]) == expected);
}

// A script is refused if it names what isn't there, so that nothing that runs it has to look.
void testDamagedScripts(const std::filesystem::path &tmp) {
    director::ScriptList list;
    const auto read = [&](const Bytes &code, const std::vector<int> &parameters = {}) {
        return readScripts(tmp, {"a"}, {director::test::makeScript({{0, parameters, {}, code}}, {"x"})}, list).message;
    };
    const std::string damaged = "has a script that is damaged, number 2";
    CHECK(read({0x44, 0, 0x01}).empty());
    for (const Bytes &code : {Bytes{0x44, 8, 0x01}, Bytes{0x44, 4, 0x01}, Bytes{0x57, 1, 0x01}, Bytes{0x4b, 0, 0x01},
                              Bytes{0x4c, 0, 0x01}, Bytes{0x56, 1, 0x01}, Bytes{0x53, 1, 0x01}, Bytes{0x53, 9, 0x01},
                              Bytes{0x54, 9, 0x01}, Bytes{0x41}, Bytes{0x01, 0x41}, Bytes{0x03}, Bytes{}})
        CHECK(read(code) == damaged);
    CHECK(read({0x01}, {1}) == damaged);
    CHECK(readScripts(tmp, {"a"}, {director::test::makeScript({}, {"x"}, {}, {}, 9)}, list)
              .message.find("a kind that isn't read, 9") != std::string::npos);
    const Bytes whole = director::test::makeScript({{0, {0}, {0}, {0x44, 0, 0x01}}}, {"x"}, {0}, {0});
    for (size_t size = 0; size < whole.size(); ++size)
        CHECK(readScripts(tmp, {"a"}, {{whole.begin(), whole.begin() + ptrdiff_t(size)}}, list));
    CHECK(!readScripts(tmp, {"a"}, {whole}, list));
}

void testNone(const std::filesystem::path &tmp) {
    test::writeFile(tmp / "a.cxt", director::test::makeMovieFile("MC95", {}));
    director::MovieFile file;
    director::ScriptList list;
    CHECK(!file.open(tmp / "a.cxt") && !list.read(file) && list.scripts().empty());
}

} // namespace

static const reluva::test::Suite kSuite("director.unit.script", {
                                                                    {"script", testScript},
                                                                    {"damaged", testDamagedScripts},
                                                                    {"none", testNone},
                                                                });
