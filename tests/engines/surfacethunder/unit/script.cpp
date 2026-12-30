// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Battleship: Surface Thunder's unit tests: .gle scripts and .slg
// layouts, made up as docs/engines/surfacethunder/formats/gle.md and
// slg.md lay them out.

#include "engines/surfacethunder/formats/script.h"

#include "common/bytes.h"
#include "tests/support/test.h"

#include <cstring>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::surfacethunder;

namespace {

void addWord(std::vector<uint8_t> &b, uint32_t v) {
    b.resize(b.size() + 4);
    writeLE32(b.data() + b.size() - 4, v);
}

std::vector<uint8_t> makeScript(uint32_t labels) {
    std::vector<uint8_t> b;
    for (uint32_t v : {0x2498affeu, 2u, 0u, 2u, labels, 0u})
        addWord(b, v);
    for (const char *name : {"START", "GATE OPEN"}) {
        b.insert(b.end(), name, name + std::strlen(name) + 1);
        addWord(b, name[0] == 'G' ? 7 : 0);
        addWord(b, 0);
        addWord(b, name[0] == 'S' ? 1 : 0xffffffff);
        addWord(b, 0xffffffff);
    }
    if (labels)
        for (uint32_t i = 0; i < 20; ++i)
            addWord(b, i == 0 ? 1 : 0xd8fa63);
    return b;
}

void testScript() {
    Script s;
    CHECK(!parseScript(makeScript(0), s));
    CHECK(s.nodes.size() == 2 && s.nodes[0].command == "START" && s.nodes[0].next[0] == 1);
    CHECK(s.nodes[1].command == "GATE OPEN" && s.nodes[1].argument == 7 && s.nodes[1].next[1] == -1);
    CHECK(s.labels.empty() && !s.nodes[0].place);
    CHECK(!parseScript(makeScript(1), s));
    CHECK(s.labels == std::vector<int32_t>({1}));
    const std::vector<uint8_t> good = makeScript(0);
    CHECK(parseScript(std::vector<uint8_t>(good.begin(), good.end() - 1), s));
    std::vector<uint8_t> extra = good;
    extra.push_back(0);
    CHECK(parseScript(extra, s));
}

void testLayout() {
    std::vector<uint8_t> b;
    for (uint32_t v : {0x277af7c5u, 2u, 1u, 0x12f5f4u, 0x4eb834u})
        addWord(b, v);
    const size_t node = b.size();
    b.resize(node + 47, 0);
    writeLE32(b.data() + node, 0x1240);
    writeLE32(b.data() + node + 4, 0x1180);
    std::memcpy(b.data() + node + 8, "SwitchON", 8);
    writeLE32(b.data() + node + 27, 1); // its argument
    writeLE32(b.data() + node + 35, 0xffffffff);
    writeLE32(b.data() + node + 39, 0xffffffff);
    writeLE32(b.data() + node + 43, 4); // the node before it
    const size_t tail = b.size();
    b.resize(tail + 51, 0);
    b[tail + 4] = 7;
    std::memcpy(b.data() + tail + 5, "SetOnce", 7);
    Script s;
    CHECK(!parseScriptLayout(b, s));
    CHECK(s.nodes.size() == 1 && s.nodes[0].command == "SwitchON" && s.nodes[0].argument == 1);
    CHECK(s.nodes[0].place && (*s.nodes[0].place)[0] == 0x1240 && (*s.nodes[0].place)[1] == 0x1180);
    CHECK(s.nodes[0].next[0] == -1 && s.nodes[0].back == 4 && s.note == "SetOnce");
    CHECK(parseScriptLayout(std::vector<uint8_t>(b.begin(), b.end() - 1), s));
    std::vector<uint8_t> mark = b;
    mark[0] ^= 1;
    CHECK(parseScriptLayout(mark, s));
}

} // namespace

static const reluva::test::Suite kSuite("surfacethunder.unit.script",
                                        {
                                            {"script", [](const std::filesystem::path &) { testScript(); }},
                                            {"layout", [](const std::filesystem::path &) { testLayout(); }},
                                        });
