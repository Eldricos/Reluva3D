// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Verify Game Files on a made-up install, the same three steps for every
// engine.

#pragma once

#include "engines/registry.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>

namespace reluva::test {

/** `name` ('/' between folders) under `dir`, found in any case as the game's files are; as given if not there. */
inline std::filesystem::path findInAnyCase(const std::filesystem::path &dir, const std::string &name) {
    const auto lower = [](std::string s) {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        return s;
    };
    std::filesystem::path path = dir;
    for (const auto &part : std::filesystem::path(name)) {
        std::filesystem::path next = path / part;
        std::error_code ec;
        for (const auto &entry : std::filesystem::directory_iterator(path, ec))
            if (lower(entry.path().filename().string()) == lower(part.string()))
                next = entry.path();
        path = next;
    }
    return path;
}

/**
 * Checks `verify`, which is `engine`'s Verify Game Files on `install`, a
 * made-up install: whole, it passes; then with `missing` deleted and
 * `damaged` overwritten with text, it fails, naming each ("X is missing",
 * "Y: why") and not `whole`, a file left as it was. Engines that check only
 * what detection does give "" for `damaged` and `whole`: their message names
 * no file, so only the failure is checked. Leaves the install broken.
 */
inline void checkVerification(const std::string &engine, const std::function<Error()> &verify,
                              const std::filesystem::path &install, const std::string &missing,
                              const std::string &damaged = {}, const std::string &whole = {}) {
    if (Error err = verify())
        return fail(engine + ": a whole install fails Verify Game Files: " + err.message);

    std::error_code ec;
    if (!std::filesystem::remove(findInAnyCase(install, missing), ec))
        return fail(engine + ": " + missing + " isn't in the made-up install");
    if (!damaged.empty())
        std::ofstream(findInAnyCase(install, damaged), std::ios::binary | std::ios::trunc)
            << "Not what the game wrote here.";
    const Error err = verify();
    if (!err)
        return fail(engine + ": Verify Game Files passes without " + missing);
    if (damaged.empty())
        return;
    for (const std::string &named : {missing + " is missing", damaged + ": "})
        if (err.message.find(named) == std::string::npos)
            fail(engine + ": Verify Game Files doesn't say \"" + named + "\": " + err.message);
    if (!whole.empty() && err.message.find(whole) != std::string::npos)
        fail(engine + ": Verify Game Files names " + whole + ", which is whole: " + err.message);
}

/** checkVerification on `engineId`'s verifyGameFiles, for `gameId`. */
inline void checkVerifyGameFiles(const std::string &engineId, const std::string &gameId,
                                 const std::filesystem::path &install, const std::string &missing,
                                 const std::string &damaged = {}, const std::string &whole = {}) {
    const MetaEngine *engine = findEngine(engineId);
    if (!engine)
        return fail(engineId + " isn't registered");
    checkVerification(
        engineId, [&] { return engine->verifyGameFiles(gameId, install); }, install, missing, damaged, whole);
}

} // namespace reluva::test
