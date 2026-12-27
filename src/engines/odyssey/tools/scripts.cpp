// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Odyssey commands for compiled scripts: one disassembled,
// and every one of an install run.

#include "common/text.h"
#include "devtools/tool.h"
#include "engines/odyssey/formats/erf_archive.h"
#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/formats/key.h"
#include "engines/odyssey/formats/ncs.h"
#include "engines/odyssey/formats/nwscript.h"
#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/formats/rim_archive.h"
#include "engines/odyssey/script/machine.h"
#include "engines/odyssey/tools/checks.h"
#include "engines/odyssey/world/world.h"

#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace {

using namespace reluva::tool;
using reluva::Error;
namespace odyssey = reluva::odyssey;
using odyssey::NCSScript;
using odyssey::NWScript;
using odyssey::tools::InstallArchive;

constexpr uint16_t kNSSType = 2009;
constexpr uint16_t kNCSType = 2010;
// For the run, fewer than the machine's own limit: a script that loops on
// routines giving back nothing would only spin.
constexpr size_t kRunLimit = 1'000'000;

// Each script of an install, by where it lies, and nwscript.nss.
struct InstallScripts {
    std::vector<std::pair<std::string, std::shared_ptr<const NCSScript>>> scripts;
    NWScript routines;
    bool haveRoutines = false;
    std::vector<std::string> failures;

    void add(const std::string &name, uint16_t type, const std::vector<uint8_t> &data) {
        if (type == kNCSType) {
            auto script = std::make_shared<NCSScript>();
            if (Error err = script->parse(data)) {
                failures.push_back(name + ": " + err.message);
                return;
            }
            scripts.emplace_back(name, std::move(script));
        } else if (type == kNSSType && !haveRoutines &&
                   reluva::text::equalsIgnoreCase(name.substr(name.rfind('/') + 1), "nwscript.nss")) {
            if (Error err =
                    routines.parse(std::string_view(reinterpret_cast<const char *>(data.data()), data.size()))) {
                failures.push_back(name + ": " + err.message);
                return;
            }
            haveRoutines = true;
        }
    }

    void read(const std::filesystem::path &root) {
        for (const InstallArchive &a : odyssey::tools::installArchives(root)) {
            const std::string where = a.path.lexically_relative(root).generic_string();
            std::vector<uint8_t> data;
            if (a.kind == InstallArchive::Kind::kKey) {
                odyssey::KeyArchive key;
                if (Error err = key.open(a.path)) {
                    failures.push_back(err.message);
                    continue;
                }
                for (const odyssey::KeyFile::Resource &r : key.key().resources())
                    if (r.type == kNCSType || r.type == kNSSType) {
                        const std::string name = key.bifPath(r.bif()).lexically_relative(root).generic_string() + "/" +
                                                 odyssey::resourceName(r.resref, r.type);
                        if (Error err = key.read(r, data))
                            failures.push_back(name + ": " + err.message);
                        else
                            add(name, r.type, data);
                    }
            } else if (a.kind == InstallArchive::Kind::kERF) {
                readArchive<odyssey::ERFArchive>(a.path, where, data);
            } else {
                readArchive<odyssey::RIMArchive>(a.path, where, data);
            }
        }
    }

    template<class A>
    void readArchive(const std::filesystem::path &path, const std::string &where, std::vector<uint8_t> &data) {
        A archive;
        if (Error err = archive.open(path)) {
            failures.push_back(err.message);
            return;
        }
        for (const typename A::Entry &e : archive.entries())
            if (e.type == kNCSType) {
                const std::string name = where + "/" + odyssey::resourceName(e.resref, e.type);
                if (Error err = archive.read(e, data))
                    failures.push_back(name + ": " + err.message);
                else
                    add(name, e.type, data);
            }
    }
};

// Routines that give back their type's empty value, counting the calls,
// and keeping each action's held code to run after.
class EmptyRoutines : public odyssey::ScriptHost {
public:
    void callRoutine(odyssey::ScriptCall &call) override {
        ++calls[call.routine];
        if (call.action)
            held.push_back(std::move(*call.action));
    }

    std::map<uint16_t, size_t> calls;
    std::vector<odyssey::ScriptSituation> held;
};

// What stopped a run, its script's name and the place taken off.
std::string reasonOf(const std::string &error) {
    const size_t colon = error.rfind(": ");
    return colon == std::string::npos ? error : error.substr(colon + 2);
}

// A compiled script, an instruction a line; with nwscript.nss, the
// routines named.
int cmdNCS(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool odyssey ncs <file.ncs> [nwscript.nss]\n");
        return 2;
    }
    Bytes data;
    if (!readFile(argv[2], data))
        return 1;
    NCSScript script;
    if (Error e = script.parse(data)) {
        std::fprintf(stderr, "%s: %s\n", argv[2], e.message.c_str());
        return 1;
    }
    NWScript routines;
    if (argc > 3) {
        Bytes text;
        if (!readFile(argv[3], text))
            return 1;
        if (Error e = routines.parse(std::string_view(reinterpret_cast<const char *>(text.data()), text.size()))) {
            std::fprintf(stderr, "%s: %s\n", argv[3], e.message.c_str());
            return 1;
        }
    }
    std::fputs(disassemble(script, argc > 3 ? &routines : nullptr).c_str(), stdout);
    return 0;
}

// Every script of an install run once as no object, its routines giving
// back nothing, and each action held run after a trip through a save's
// layout: how many finish, and what stops the others.
int cmdScripts(int argc, char **argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: reluva-tool odyssey scripts <game folder>\n");
        return 2;
    }
    InstallScripts install;
    install.read(argv[2]);
    if (!install.haveRoutines)
        install.failures.push_back(std::string(argv[2]) + " has no nwscript.nss");
    for (const std::string &f : install.failures)
        std::printf("failed: %s\n", f.c_str());
    if (!install.haveRoutines)
        return 1;
    EmptyRoutines host;
    odyssey::ScriptMachine machine(install.routines, host);
    machine.setInstructionLimit(kRunLimit);
    size_t finished = 0;
    size_t instructions = 0;
    std::map<std::string, size_t> stopped;
    std::map<std::string, std::string> example;
    const auto count = [&](const odyssey::ScriptMachine::Result &r) {
        instructions += r.instructions;
        if (r.finished) {
            ++finished;
            return;
        }
        const std::string why = reasonOf(r.error);
        if (!stopped[why]++)
            example[why] = r.error;
    };
    for (const auto &[name, script] : install.scripts)
        count(machine.run(script, name, 1));
    // Each held action once, without the actions it holds in turn.
    std::vector<odyssey::ScriptSituation> held = std::move(host.held);
    host.held.clear();
    size_t heldRun = 0;
    size_t heldSaved = 0;
    for (const odyssey::ScriptSituation &s : held) {
        odyssey::GFFStruct saved;
        odyssey::saveSituation(s, saved, nullptr);
        odyssey::ScriptSituation back;
        if (Error err = odyssey::loadSituation(saved, back, nullptr, {})) {
            install.failures.push_back(s.name + ": " + err.message);
            std::printf("failed: %s: %s\n", s.name.c_str(), err.message.c_str());
            continue;
        }
        back.self = s.self;
        heldSaved +=
            back.stack.size() == s.stack.size() && back.resumeAt == s.resumeAt && back.basePointer == s.basePointer;
        ++heldRun;
        count(machine.resume(back));
    }
    size_t routines = 0;
    size_t calls = 0;
    for (const auto &[routine, n] : host.calls) {
        ++routines;
        calls += n;
    }
    std::printf("scripts: %zu run and %zu actions held after them, %zu finished, %zu instructions; %zu calls to "
                "%zu routines\n",
                install.scripts.size(), heldRun, finished, instructions, calls, routines);
    std::printf("held: %zu saved and read back the same\n", heldSaved);
    // The routines any script calls, against those written.
    std::set<int32_t> called;
    for (const auto &[name, script] : install.scripts)
        for (const odyssey::NCSInstruction &i : script->instructions())
            if (i.op == odyssey::NCSOp::kAction)
                called.insert(i.value);
    const std::vector<std::string> written = odyssey::World::written();
    const std::set<std::string> writtenNames(written.begin(), written.end());
    size_t calledWritten = 0;
    for (const int32_t routine : called)
        if (const odyssey::NWScriptRoutine *r = install.routines.routine(uint16_t(routine)))
            calledWritten += writtenNames.count(r->name);
    std::printf("routines: %zu of %zu called by the scripts, %zu of those written, %zu not; %zu written in all\n",
                called.size(), install.routines.routines().size(), calledWritten, called.size() - calledWritten,
                written.size());
    for (const auto &[why, n] : stopped)
        std::printf("stopped %zu: %s (as %s)\n", n, why.c_str(), example[why].c_str());
    return install.failures.empty() ? 0 : 1;
}

const Commands kCommands("odyssey",
                         {
                             {"scripts", "<game folder>",
                              "run every compiled script of an install once, its routines giving back nothing, and "
                              "each action held after; count those that finish and what stops the others",
                              cmdScripts},
                             {"ncs", "<file.ncs> [nwscript.nss]",
                              "disassemble a compiled script, an instruction a line; with nwscript.nss, naming "
                              "the routines",
                              cmdNCS},
                         });

} // namespace
