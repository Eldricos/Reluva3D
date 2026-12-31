// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/text.h"
#include "engines/tgb/script/machine.h"

#include <algorithm>
#include <memory>
#include <numeric>
#include <string>
#include <vector>

// The program's functions for files and their names.

namespace reluva::tgb {

namespace {

// A path's folder, name and extension with its dot.
struct PathParts {
    explicit PathParts(const std::string &path) {
        const size_t slash = path.rfind('/');
        folder = slash == std::string::npos ? "" : path.substr(0, slash);
        name = slash == std::string::npos ? path : path.substr(slash + 1);
        const size_t dot = name.rfind('.');
        base = name.substr(0, dot);
        extension = dot == std::string::npos ? "" : name.substr(dot);
    }
    std::string folder;
    std::string name;
    std::string base;
    std::string extension;
};

} // namespace

void addFileFunctions(Machine &machine) {
    machine.addFunction("fileExt", 1, 1,
                        [](Machine &, const Arguments &a) -> Answer { return PathParts(a[0]).extension; });
    machine.addFunction("fileBase", 1, 1, [](Machine &, const Arguments &a) -> Answer { return PathParts(a[0]).base; });
    machine.addFunction("fileName", 1, 1, [](Machine &, const Arguments &a) -> Answer { return PathParts(a[0]).name; });
    machine.addFunction("filePath", 1, 1,
                        [](Machine &, const Arguments &a) -> Answer { return PathParts(a[0]).folder; });
    machine.addFunction("expandFilename", 1, 1,
                        [](Machine &m, const Arguments &a) -> Answer { return m.expandPath(a[0]); });
    machine.addFunction("isFile", 1, 1,
                        [](Machine &m, const Arguments &a) -> Answer { return m.files().exists(m.expandPath(a[0])); });
    machine.addFunction("fileDelete", 1, 1,
                        [](Machine &m, const Arguments &a) -> Answer { return m.files().remove(m.expandPath(a[0])); });

    machine.addFunction("setModPaths", 1, 1, [](Machine &m, const Arguments &a) -> Answer {
        for (const std::string &missing : m.files().setFolders(a[0]))
            m.log(Machine::Tone::kError, "setModPaths: invalid mod path directory name: '" + missing + "'");
        return {};
    });
    machine.addFunction("getModPaths", 0, 0, [](Machine &m, const Arguments &) -> Answer {
        const std::vector<std::string> &folders = m.files().folders();
        return std::accumulate(folders.begin(), folders.end(), std::string(), [](std::string all, const auto &folder) {
            return std::move(all) + (all.empty() ? "" : ";") + folder;
        });
    });

    // What findFirstFile found, and how far findNextFile is through it: past
    // the end that gives an empty name once, and starts again.
    struct Found {
        std::vector<std::string> names;
        size_t next = 0;
    };
    const auto found = std::make_shared<Found>();
    const auto next = [found](Machine &, const Arguments &) -> Answer {
        if (found->next < found->names.size())
            return found->names[found->next++];
        found->next = 0;
        return {};
    };
    machine.addFunction("findFirstFile", 1, 1, [found, next](Machine &m, const Arguments &a) -> Answer {
        *found = {m.files().matching(m.expandPath(a[0])), 0};
        return next(m, a);
    });
    machine.addFunction("findNextFile", 1, 1, next);
    machine.addFunction("getFileCount", 1, 1, [](Machine &m, const Arguments &a) -> Answer {
        return int32_t(m.files().matching(m.expandPath(a[0])).size());
    });
}

} // namespace reluva::tgb
