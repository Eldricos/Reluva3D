// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Torque Game Builder commands for scripts: a script's code
// as text, and what the scripts use of the program.

#include "common/fs.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/tgb/formats/script.h"
#include "engines/tgb/script/compiler.h"
#include "engines/tgb/script/files.h"
#include "engines/tgb/script/machine.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tgb;
using namespace reluva::tool;

Error readCode(const std::filesystem::path &path, std::vector<Instruction> &code) {
    std::vector<uint8_t> file;
    if (!readFile(path, file))
        return Error::fail("The file can't be read");
    CompiledScript script;
    if (Error err = script.read(file))
        return err;
    return script.takeApart(code);
}

int cmdScript(int argc, char **argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: reluva-tool tgb script <file.dso or file.cs>\n");
        return 2;
    }
    std::vector<uint8_t> file;
    CompiledScript script;
    if (!readFile(argv[2], file)) {
        std::fprintf(stderr, "%s: The file can't be read\n", argv[2]);
        return 1;
    }
    if (fs::toLower(std::filesystem::path(argv[2]).extension().string()) == ".dso") {
        if (Error err = script.read(file)) {
            std::fprintf(stderr, "%s: %s\n", argv[2], err.message.c_str());
            return 1;
        }
    } else {
        CompiledText compiled = compileScript({reinterpret_cast<const char *>(file.data()), file.size()});
        for (const CompiledText::Message &message : compiled.messages)
            std::fprintf(stderr, "%s (%u): %s\n", argv[2], unsigned(message.line), message.text.c_str());
        if (compiled.errorLine) {
            std::fprintf(stderr, "%s (%u): This isn't TorqueScript\n", argv[2], unsigned(compiled.errorLine));
            return 1;
        }
        script = std::move(compiled.script);
    }
    std::vector<Instruction> code;
    if (Error err = script.takeApart(code)) {
        std::fprintf(stderr, "%s: %s\n", argv[2], err.message.c_str());
        return 1;
    }
    for (const std::string &line : listScript(code, script.lineMarks()))
        std::printf("%s\n", line.c_str());
    return 0;
}

// A name as it's first written, and how often it's used in any case.
class Uses {
public:
    void add(const std::string &name) {
        auto &[written, count] = _uses.try_emplace(fs::toLower(name), name, 0).first->second;
        count++;
    }
    void leaveOut(const std::set<std::string> &names) {
        std::erase_if(_uses, [&](const auto &use) { return names.count(use.first) != 0; });
    }
    void print(const char *what) const {
        std::printf("%s: %zu\n", what, _uses.size());
        for (const auto &[key, use] : _uses)
            std::printf("  %5d  %s\n", use.second, use.first.c_str());
    }

private:
    std::map<std::string, std::pair<std::string, int>> _uses;
};

struct ProgramUses {
    Uses classes;
    Uses functions;
    Uses methods;
    Uses fields;
    std::set<std::string> ownFunctions; // those the scripts have themselves, in lower case
    std::set<std::string> ownMethods;
};

void addDefinitions(const std::vector<Instruction> &code, ProgramUses &uses) {
    for (const Instruction &instruction : code) {
        if (instruction.op != Op::kDeclareFunction)
            continue;
        const std::string name = fs::toLower(instruction.operands[0].text);
        const std::string space = fs::toLower(instruction.operands[1].text);
        if (space.empty()) {
            uses.ownFunctions.insert(name);
        } else {
            uses.ownMethods.insert(name);
            uses.ownFunctions.insert(space + "::" + name);
        }
    }
}

void addUses(const std::vector<Instruction> &code, ProgramUses &uses) {
    bool started = false; // a call or an object has been, whose first argument is next
    std::string first;
    for (const Instruction &instruction : code) {
        if (instruction.op == Op::kStartCall) {
            started = true;
            first.clear();
        } else if (started && (instruction.op == Op::kName || instruction.op == Op::kText)) {
            first = instruction.operands[0].text;
        } else if (instruction.op == Op::kEndArgument) {
            started = false;
        } else if (instruction.op == Op::kCreateObject) {
            uses.classes.add(first.empty() ? "(worked out as it runs)" : first);
        } else if (instruction.op == Op::kField) {
            uses.fields.add(instruction.operands[0].text);
        } else if (instruction.op == Op::kCall || instruction.op == Op::kFindAndCall) {
            constexpr uint32_t kFunction = 0;
            constexpr uint32_t kMethod = 1;
            const std::string &space = instruction.operands[1].text;
            if (instruction.operands[2].code == kMethod)
                uses.methods.add(instruction.operands[0].text);
            else if (instruction.operands[2].code == kFunction)
                uses.functions.add((space.empty() ? "" : space + "::") + instruction.operands[0].text);
        }
    }
}

int cmdUses(int argc, char **argv) {
    if (argc != 3 && argc != 4) {
        std::fprintf(stderr, "usage: reluva-tool tgb uses <game folder> [folder in it]\n");
        return 2;
    }
    const std::filesystem::path root = argv[2];
    const std::string only = argc == 4 ? std::string(argv[3]) + "/" : "";
    std::vector<std::string> paths;
    std::error_code ec;
    for (const auto &entry : std::filesystem::recursive_directory_iterator(root, ec))
        if (entry.is_regular_file() && fs::toLower(entry.path().extension().string()) == ".dso")
            paths.push_back(entry.path().lexically_relative(root).generic_string());
    if (ec) {
        std::fprintf(stderr, "%s: %s\n", argv[2], ec.message().c_str());
        return 1;
    }
    std::stable_sort(paths.begin(), paths.end());
    ProgramUses uses;
    int read = 0;
    for (const std::string &path : paths) {
        std::vector<Instruction> code;
        if (Error err = readCode(root / path, code)) {
            std::fprintf(stderr, "%s: %s\n", path.c_str(), err.message.c_str());
            return 1;
        }
        addDefinitions(code, uses);
        if (path.starts_with(only)) {
            addUses(code, uses);
            read++;
        }
    }
    uses.functions.leaveOut(uses.ownFunctions);
    uses.methods.leaveOut(uses.ownMethods);
    std::printf("What %d scripts use that no script has:\n", read);
    uses.classes.print("Classes");
    uses.functions.print("Functions");
    uses.methods.print("Methods");
    uses.fields.print("Fields, the scripts' own among them");
    return 0;
}

int cmdRun(int argc, char **argv) {
    if (argc < 4 || argc > 6) {
        std::fprintf(stderr,
                     "usage: reluva-tool tgb run <game folder> <script in it> [milliseconds] [folder to write to]\n");
        return 2;
    }
    const std::string script = argv[3];
    ScriptFiles files(argv[2], argc > 5 ? argv[5] : "");
    files.setFolders(script.substr(0, script.find('/')));
    Machine::Host host;
    host.log = [](Machine::Tone, const std::string &line) { std::printf("%s\n", line.c_str()); };
    Machine machine(std::move(files), std::move(host));
    if (!machine.runFile(script))
        return 1;
    if (argc > 4)
        machine.advance(uint32_t(parseNumber(argv[4])));
    return 0;
}

const Commands
    kCommands("tgb", {
                         {"script", "<file.dso or file.cs>",
                          "print a script's code: a compiled one's, or what one that is text compiles to", cmdScript},
                         {"run", "<game folder> <script in it> [milliseconds] [folder to write to]",
                          "run a script, and what it asks for in the time after, and print the log", cmdRun},
                         {"uses", "<game folder> [folder in it]",
                          "count the program's classes, functions, methods and fields that the scripts (those in "
                          "one folder, say ghost_hunter) use",
                          cmdUses},
                     });

} // namespace
