// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/text.h"
#include "engines/tgb/script/escapes.h"
#include "engines/tgb/script/machine.h"
#include "engines/tgb/script/values.h"

#include <memory>
#include <numeric>
#include <string>
#include <utility>
#include <vector>

// The program's functions for the log, for running scripts and files, for
// packages, variables and calls for later.

namespace reluva::tgb {

namespace {

constexpr size_t kAny = Machine::kAnyNumber;

Function::Native logger(Machine::Tone tone) {
    return [tone](Machine &machine, const Arguments &a) -> Answer {
        machine.log(tone, std::accumulate(a.begin(), a.end(), std::string()));
        return {};
    };
}

Answer scheduleCall(Machine &machine, const Arguments &a) {
    const Object *const object = machine.objects().find(a[1]);
    if (!object && a[1] != "0" && !a[1].empty())
        return 0;
    return machine.schedule(textInteger(a[0]), object, false, Arguments(a.begin() + 2, a.end()));
}

// The variables that match a pattern, as lines of a script that sets them.
Answer exportVariables(Machine &machine, const Arguments &a) {
    std::string lines;
    for (const auto &[name, variable] : machine.variablesMatching(a[0])) {
        const std::string value = variable->text();
        const std::string line = *name + " = " + (variable->isText() ? "\"" + escapedText(value) + "\"" : value) + ";";
        if (a.size() > 1)
            lines += line + "\r\n";
        else
            machine.log(Machine::Tone::kPlain, line);
    }
    if (a.size() < 2 || lines.empty())
        return {};
    const std::string file = machine.expandPath(a[1]);
    if (a.size() > 2 && writtenNumber(a[2]) != 0)
        if (const auto before = machine.files().read(file))
            lines.insert(lines.begin(), before->begin(), before->end());
    if (!machine.files().write(file, lines))
        machine.log(Machine::Tone::kError, "export: " + file + " can't be written");
    return {};
}

} // namespace

void addProgramFunctions(Machine &machine) {
    machine.addFunction("echo", 1, kAny, logger(Machine::Tone::kPlain));
    machine.addFunction("warn", 1, kAny, logger(Machine::Tone::kWarning));
    machine.addFunction("error", 1, kAny, logger(Machine::Tone::kError));

    machine.addFunction("eval", 1, 1, [](Machine &m, const Arguments &a) -> Answer { return m.evaluate(a[0]); });
    machine.addFunction("exec", 1, 3, [](Machine &m, const Arguments &a) -> Answer { return m.runFile(a[0]); });
    machine.addFunction("call", 1, kAny, [](Machine &m, const Arguments &a) -> Answer {
        return m.call(a[0], Arguments(a.begin() + 1, a.end()));
    });
    machine.addFunction("quit", 0, 0, [](Machine &m, const Arguments &) -> Answer {
        m.quit();
        return {};
    });

    machine.addFunction("activatePackage", 1, 1, [](Machine &m, const Arguments &a) -> Answer {
        m.activatePackage(a[0]);
        return {};
    });
    machine.addFunction("deactivatePackage", 1, 1, [](Machine &m, const Arguments &a) -> Answer {
        m.deactivatePackage(a[0]);
        return {};
    });
    machine.addFunction("isPackage", 1, 1, [](Machine &m, const Arguments &a) -> Answer { return m.isPackage(a[0]); });

    machine.addFunction("export", 1, 3, exportVariables);
    machine.addFunction("deleteVariables", 1, 1, [](Machine &m, const Arguments &a) -> Answer {
        m.deleteVariables(a[0]);
        return {};
    });

    machine.addFunction("schedule", 3, kAny, scheduleCall);
    machine.addFunction("cancel", 1, 1, [](Machine &m, const Arguments &a) -> Answer {
        m.cancel(textInteger(a[0]));
        return {};
    });
    machine.addFunction("isEventPending", 1, 1,
                        [](Machine &m, const Arguments &a) -> Answer { return m.isPending(textInteger(a[0])); });
    machine.addFunction("getSimTime", 0, 0, [](Machine &m, const Arguments &) -> Answer { return int32_t(m.time()); });
    machine.addFunction("getLocalTime", 0, 0, [](Machine &m, const Arguments &) -> Answer {
        return m.host().localTime ? m.host().localTime() : std::string();
    });
}

} // namespace reluva::tgb
