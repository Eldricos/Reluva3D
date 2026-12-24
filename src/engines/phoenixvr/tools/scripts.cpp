// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Phoenix VR commands for the scripts and their hot spots.

#include "common/fs.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/phoenixvr/formats/hotspots.h"
#include "engines/phoenixvr/formats/script.h"
#include "engines/phoenixvr/game/interpreter.h"

#include <cstdio>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <system_error>
#include <tuple>

namespace {

using namespace reluva;
using namespace reluva::phoenixvr;
using namespace reluva::tool;

bool readScript(const std::filesystem::path &file, Script &out, bool quiet = false) {
    std::vector<uint8_t> data;
    if (!readFile(file, data)) {
        std::fprintf(stderr, "%s: can't be read\n", file.generic_string().c_str());
        return false;
    }
    if (Error err = parseScript({reinterpret_cast<const char *>(data.data()), data.size()}, out)) {
        if (!quiet)
            std::fprintf(stderr, "%s: %s\n", file.generic_string().c_str(), err.message.c_str());
        return false;
    }
    return true;
}

std::string joined(const std::vector<std::string> &args) {
    std::string s;
    for (const std::string &a : args)
        s += (s.empty() ? "" : ", ") + a;
    return s;
}

void printStatements(const std::vector<Statement> &list, int depth) {
    const std::string indent(depth * 2, ' ');
    for (const Statement &st : list) {
        switch (st.kind) {
        case Statement::Kind::kCommand:
            std::printf("%s%s(%s)\n", indent.c_str(), st.name.c_str(), joined(st.args).c_str());
            break;
        case Statement::Kind::kAssign:
            std::printf("%s%s = %s\n", indent.c_str(), st.name.c_str(), st.args[0].c_str());
            break;
        case Statement::Kind::kIf: {
            std::string conds;
            for (const Condition &c : st.conditions)
                conds += (conds.empty() ? ""
                          : st.any      ? " or "
                                        : " and ") +
                         c.left + (c.op.empty() ? "" : " " + c.op + " " + c.right);
            std::printf("%sif %s\n", indent.c_str(), conds.c_str());
            printStatements(st.then, depth + 1);
            if (!st.otherwise.empty()) {
                std::printf("%selse\n", indent.c_str());
                printStatements(st.otherwise, depth + 1);
            }
            break;
        }
        }
    }
}

// A script as it was read: its variables, warps and tests.
int cmdScript(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool phoenixvr script <script.lst>\n");
        return 2;
    }
    Script script;
    if (!readScript(argv[2], script))
        return 1;
    for (const Variable &v : script.variables)
        std::printf("var %s%s%s\n", v.name.c_str(), v.value.empty() ? "" : " = ", v.value.c_str());
    for (const Warp &w : script.warps) {
        std::printf("\nwarp %s, %s (line %d)\n", w.picture.c_str(), w.hotSpots.c_str(), w.line);
        for (const Test &t : w.tests) {
            std::printf("  %s %d\n", t.sub ? "stest" : "test", t.id);
            const std::tuple<const char *, const std::vector<Statement> *, bool> parts[] = {
                {"unmarked", &t.lines, !t.lines.empty()},
                {"click", &t.click, t.hasClick},
                {"in", &t.enter, t.hasEnter},
                {"out", &t.leave, t.hasLeave}};
            for (const auto &[label, part, shown] : parts) {
                if (!shown)
                    continue;
                std::printf("    %s:\n", label);
                printStatements(*part, 3);
            }
        }
    }
    return 0;
}

void countCommands(const std::vector<Statement> &list, std::map<std::string, int> &counts) {
    for (const Statement &st : list) {
        if (st.kind == Statement::Kind::kCommand)
            counts[fs::toLower(st.name)]++;
        countCommands(st.then, counts);
        countCommands(st.otherwise, counts);
    }
}

// The names a script's lines use as variables that it doesn't declare (as
// written: the game's names are matched in their case).
void checkNames(const Interpreter &in, const std::vector<Statement> &list, std::set<std::pair<int, std::string>> &out) {
    static const std::set<std::string> kSetters = {"add", "sub", "mul", "div", "and", "or", "not"};
    for (const Statement &st : list) {
        std::vector<std::string> words;
        if (st.kind == Statement::Kind::kAssign) {
            words = {st.name, st.args[0]};
        } else if (st.kind == Statement::Kind::kIf) {
            for (const Condition &c : st.conditions)
                words.insert(words.end(), {c.left, c.right});
        } else if (kSetters.count(fs::toLower(st.name))) {
            words = st.args;
        }
        for (const std::string &w : words)
            if (!w.empty() && !in.evaluate(w))
                out.insert({st.line, w});
        checkNames(in, st.then, out);
        checkNames(in, st.otherwise, out);
    }
}

// Every script under a game's folder read, each warp's files looked for,
// the names its lines use as variables checked, and the commands they use
// counted.
int cmdScriptCheck(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool phoenixvr script-check <game folder>\n");
        return 2;
    }
    const std::filesystem::path root = argv[2];
    std::error_code ec;
    int scripts = 0;
    int failed = 0;
    int missing = 0;
    int warps = 0;
    int undeclared = 0;
    std::map<std::string, int> counts;
    for (const auto &entry : std::filesystem::recursive_directory_iterator(root, ec)) {
        if (!entry.is_regular_file() || fs::toLower(entry.path().filename().string()) != "script.lst")
            continue;
        scripts++;
        Script script;
        if (!readScript(entry.path(), script)) {
            failed++;
            continue;
        }
        const std::filesystem::path dir = entry.path().parent_path();
        Interpreter in;
        in.load(script);
        std::set<std::pair<int, std::string>> unknown;
        for (const Warp &w : script.warps) {
            warps++;
            for (const Test &t : w.tests) {
                for (const auto *part : {&t.lines, &t.click, &t.enter, &t.leave})
                    checkNames(in, *part, unknown);
                countCommands(t.lines, counts);
                countCommands(t.click, counts);
                countCommands(t.enter, counts);
                countCommands(t.leave, counts);
            }
            for (const std::string &file : {w.picture, w.hotSpots}) {
                if (file.empty() || fs::findFile(dir, file))
                    continue;
                std::printf("%s line %d: no %s\n", entry.path().lexically_relative(root).generic_string().c_str(),
                            w.line, file.c_str());
                missing++;
            }
        }
        for (const auto &[line, name] : unknown)
            std::printf("%s line %d: no variable %s\n", entry.path().lexically_relative(root).generic_string().c_str(),
                        line, name.c_str());
        undeclared += static_cast<int>(unknown.size());
    }
    std::printf("\n%d scripts, %d unreadable; %d warps, %d of their files missing; %d names not declared\n", scripts,
                failed, warps, missing, undeclared);
    for (const auto &[name, n] : counts)
        std::printf("%6d  %s\n", n, name.c_str());
    return failed ? 1 : 0;
}

// A .tst file's hot spots, in degrees.
int cmdHotSpots(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool phoenixvr hotspots <file.tst>\n");
        return 2;
    }
    std::vector<uint8_t> data;
    std::vector<HotSpot> spots;
    if (!readFile(argv[2], data)) {
        std::fprintf(stderr, "%s: can't be read\n", argv[2]);
        return 1;
    }
    if (Error err = parseHotSpots(data, spots)) {
        std::fprintf(stderr, "%s: %s\n", argv[2], err.message.c_str());
        return 1;
    }
    const float deg = 180.0f / 3.14159265f;
    for (size_t i = 0; i < spots.size(); i++)
        std::printf("%3zu  yaw %7.2f to %7.2f  pitch %7.2f to %7.2f\n", i, spots[i].yaw0 * deg, spots[i].yaw1 * deg,
                    spots[i].pitch0 * deg, spots[i].pitch1 * deg);
    return 0;
}

const Commands kCommands(
    "phoenixvr",
    {
        {"script", "<script.lst>", "print a script as it's read: variables, warps, tests", cmdScript},
        {"script-check", "<game folder>",
         "read every script in a game's folder, look for each warp's files, count the commands", cmdScriptCheck},
        {"hotspots", "<file.tst>", "print a warp's hot spots, in degrees", cmdHotSpots},
    });

} // namespace
