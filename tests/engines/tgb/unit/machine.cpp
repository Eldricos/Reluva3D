// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The script machine: that scripts log what they do in the original
// program, whose logs are beside them in data/scripts/, and that no script
// does harm.

#include "common/stream.h"
#include "engines/tgb/script/compiler.h"
#include "engines/tgb/script/machine.h"

#include "tests/engines/tgb/game_writer.h"
#include "tests/support/damage.h"
#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::tgb;
using tgb::test::Bytes;
using tgb::test::compiledFile;

namespace {

namespace stdfs = std::filesystem;

const stdfs::path kData = RELUVA_SOURCE_DIR "/tests/engines/tgb/data/scripts";

std::string readText(const stdfs::path &path) {
    std::vector<uint8_t> file;
    CHECK(readFile(path, file));
    std::string text(file.begin(), file.end());
    std::erase(text, '\r'); // as Git may have added
    return text;
}

// A machine with a game folder of its own, and what it logs.
class Run {
public:
    explicit Run(const stdfs::path &tmp, std::function<bool()> givesUp = nullptr)
        : _game(tmp / "game"), _machine(files(tmp), host(std::move(givesUp))) {}

    void add(const std::string &name, const Bytes &file) {
        stdfs::create_directories((_game / name).parent_path());
        CHECK(writeFile(_game / name, file));
    }
    void add(const std::string &name, const std::string &text) { add(name, Bytes(text.begin(), text.end())); }
    Machine &machine() { return _machine; }
    std::string log;

private:
    static ScriptFiles files(const stdfs::path &tmp) {
        stdfs::create_directories(tmp / "game" / "ghost_hunter");
        stdfs::create_directories(tmp / "written");
        ScriptFiles files(tmp / "game", tmp / "written");
        files.setFolders("ghost_hunter");
        return files;
    }
    Machine::Host host(std::function<bool()> givesUp) {
        Machine::Host host;
        host.log = [this](Machine::Tone, const std::string &line) { log += line + "\n"; };
        host.givesUp = std::move(givesUp);
        return host;
    }

    stdfs::path _game;
    Machine _machine;
};

// A log as the recorded ones are kept: without empty lines, what's said of
// files compiled, and objects' numbers, which start elsewhere in the program.
std::string plainLog(const std::string &log) {
    std::string plain;
    for (size_t at = 0; at < log.size();) {
        const size_t end = std::min(log.find('\n', at), log.size());
        const std::string line = log.substr(at, end - at);
        at = end + 1;
        if (line.empty() || line.starts_with("Compiling ") || line.starts_with("Loading compiled"))
            continue;
        for (size_t n = 0; n < line.size();) {
            const size_t digits = line[n] == '(' ? line.find_first_not_of("0123456789", n + 1) : n;
            if (digits != std::string::npos && digits >= n + 5 && line[digits] == ')') {
                plain += "(id)";
                n = digits + 1;
            } else {
                plain += line[n++];
            }
        }
        plain += '\n';
    }
    return plain;
}

void testAsProgram(const stdfs::path &tmp, const std::string &name) {
    Run run(tmp);
    run.add("ghost_hunter/t/" + name + ".cs", readText(kData / (name + ".cs")));
    CHECK(run.machine().runFile("ghost_hunter/t/" + name + ".cs"));
    run.machine().advance(1000);
    const std::string ours = plainLog(run.log);
    const std::string theirs = readText(kData / (name + ".log"));
    CHECK(!theirs.empty() && ours == theirs);
    if (ours == theirs)
        return;
    const auto [a, b] = std::mismatch(ours.begin(), ours.end(), theirs.begin(), theirs.end());
    const auto from = size_t(std::max<ptrdiff_t>(a - ours.begin() - 200, 0));
    std::printf("ours:\n%s\nthe program's:\n%s\n", ours.substr(from, 400).c_str(), theirs.substr(from, 400).c_str());
}

void testRunaway(const stdfs::path &tmp) {
    int asked = 0;
    Run run(tmp, [&] { return ++asked == 3; });
    Machine &machine = run.machine();
    CHECK(machine.evaluate("function deep(%n) { return deep(%n + 1); } deep(0); return 7;") == "7");
    CHECK(run.log.find("Too many calls") != std::string::npos);
    asked = 0;
    machine.evaluate("function ever() { while (true) $n++; } ever(); $after = 1;");
    CHECK(asked == 3 && machine.variable("$after").empty());
    CHECK(machine.evaluate("return 1 + 1;") == "2");
}

void testDeleting(const stdfs::path &tmp) {
    // Objects that do things to each other as they go.
    Run run(tmp);
    Machine &machine = run.machine();
    machine.evaluate("function More::onRemove(%this) { $gone++; G.add(new ScriptObject() { class = More; }); }"
                     "new SimGroup(G) { new ScriptObject() { class = More; }; }; G.delete();");
    CHECK(machine.variable("$gone") == "1" && machine.evaluate("return isObject(G);") == "0");
    machine.evaluate("function Own::onAdd(%this) { %this.delete(); $added = 1; }"
                     "$own = new ScriptObject(O) { class = Own; x = 1; };");
    CHECK(machine.variable("$added") == "1" && machine.evaluate("return isObject(O);") == "0");
    machine.evaluate(
        "function Pair::onRemove(%this) { $pair++; %this.other.delete(); }"
        "new ScriptObject(A) { class = Pair; other = B; }; new ScriptObject(B) { class = Pair; other = A; };"
        "A.delete();");
    CHECK(machine.variable("$pair") == "2" && machine.evaluate("return isObject(A) @ isObject(B);") == "00");
    machine.evaluate("new SimGroup(X); new SimGroup(Y); X.add(Y); Y.add(X); X.delete();");
    CHECK(machine.evaluate("return isObject(X) @ isObject(Y);") == "00");
}

void testCompiled(const stdfs::path &tmp) {
    // What was compiled from a script runs where the script itself is missing.
    Run run(tmp);
    const CompiledText compiled = compileScript("function f(%a) { return %a @ \"!\"; } $x = f(1.5);");
    CHECK(compiled.errorLine == 0);
    CHECK(!run.machine().runFile("ghost_hunter/f.cs"));
    run.add("ghost_hunter/f.cs.dso", compiledFile(compiled.script.parts()));
    CHECK(run.machine().runFile("ghost_hunter/f.cs") && run.machine().variable("$x") == "1.5!");
    run.add("ghost_hunter/f.cs.dso", Bytes{1, 2, 3});
    CHECK(!run.machine().runFile("ghost_hunter/f.cs"));
}

void testWritten(const stdfs::path &tmp) {
    // A script's files go to our folder, and never over the game's.
    Run run(tmp);
    run.add("ghost_hunter/a.txt", "game");
    run.machine().evaluate("$f = new FileObject(); $f.openForWrite(\"ghost_hunter/a.txt\"); $f.writeLine(\"ours\");"
                           "$f.close(); $f.openForRead(\"ghost_hunter/a.txt\"); $line = $f.readLine(); $f.close();"
                           "$out = $f.openForWrite(\"ghost_hunter/../../../out.txt\"); $f.close();");
    CHECK(run.machine().variable("$line") == "ours");
    CHECK(readText(tmp / "game/ghost_hunter/a.txt") == "game");
    CHECK(run.machine().variable("$out") == "0" && !stdfs::exists(tmp / "out.txt"));
}

void testDamage(const stdfs::path &tmp) {
    // Loops that no longer end are given up on.
    int n = 0;
    for (const std::string name : {"calls.cs", "objects.cs", "text.cs"}) {
        const Bytes file = compiledFile(compileScript(readText(kData / name)).script.parts());
        reluva::test::eachDamaged(file, 300, [&](const Bytes &damaged) {
            const stdfs::path folder = tmp / std::to_string(n++);
            Run run(folder, [] { return true; });
            run.add("ghost_hunter/t/a.cs.dso", damaged);
            run.machine().runFile("ghost_hunter/t/a.cs");
            run.machine().advance(1000);
            stdfs::remove_all(folder);
        });
    }
}

} // namespace

static const reluva::test::Suite
    kSuite("tgb.unit.machine", {
                                   {"text", [](const stdfs::path &tmp) { testAsProgram(tmp, "text"); }},
                                   {"values", [](const stdfs::path &tmp) { testAsProgram(tmp, "values"); }},
                                   {"calls", [](const stdfs::path &tmp) { testAsProgram(tmp, "calls"); }},
                                   {"objects", [](const stdfs::path &tmp) { testAsProgram(tmp, "objects"); }},
                                   {"files", [](const stdfs::path &tmp) { testAsProgram(tmp, "files"); }},
                                   {"schedule", [](const stdfs::path &tmp) { testAsProgram(tmp, "schedule"); }},
                                   {"runaway", testRunaway},
                                   {"deleting", testDeleting},
                                   {"compiled", testCompiled},
                                   {"written", testWritten},
                                   {"damage", testDamage},
                               });
