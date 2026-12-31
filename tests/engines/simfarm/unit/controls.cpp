// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The game's controls, and the keys of its program they are.

#include "engines/simfarm/controls.h"
#include "tests/support/test.h"
#include "tests/support/win16_keys.h"

#include <filesystem>
#include <set>
#include <string>

namespace {

using namespace reluva;
using test::KeyPlayer;

void testKeys(const std::filesystem::path &) {
    KeyPlayer p(simfarm::controls());
    p.key(key::kLCtrl, true);
    p.key('s', true, keymod::kCtrl);
    CHECK(p.after(200) == "+11 +53 "); // Save Game
    p.key('s', false, keymod::kCtrl);
    p.key(key::kLCtrl, false);
    CHECK(p.after(200) == "-53 -11 ");
    // A key that's no control's is the program's all the same: the words typed
    // in the Edit window, the loan at the bank.
    p.key('l', true);
    p.key('l', false);
    p.key('5', true);
    p.key('5', false);
    CHECK(p.after(200) == "+4c -4c +35 -35 ");
}

void testControls(const std::filesystem::path &) {
    std::set<std::string> ids;
    std::set<std::string> seen;
    for (const x86::Win16Control &c : simfarm::controls()) {
        CHECK(*c.label && !c.defaults.empty() && ids.insert(c.id).second);
        for (const std::string &token : c.defaults)
            if (!input::validBinding(token) || !seen.insert(token).second)
                test::fail(std::string(c.id) + ": " + token + " isn't a binding, or is another's too");
        // On another key, the program is given what its own gives it.
        KeyPlayer changed(simfarm::controls(), {{std::string("binding.") + c.context + "." + c.id, "key:F9"}});
        changed.key(key::kF1 + 8, true);
        const std::string given = changed.after(200);
        KeyPlayer own(simfarm::controls());
        if (c.button >= 0) {
            own.mouse(c.button == 0 ? MouseButton::kLeft : MouseButton::kRight, true);
        } else {
            if (c.modifiers)
                own.key(c.modifiers == keymod::kAlt ? key::kLAlt : key::kLCtrl, true);
            own.key(c.key, true, c.modifiers);
        }
        if (given.empty() || own.after(200) != given)
            test::fail(std::string(c.id) + " gives " + given);
    }
}

} // namespace

static const test::Suite kSuite("simfarm.unit.controls", {{"keys", testKeys}, {"every control", testControls}});
