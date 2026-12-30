// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The in-game shortcuts' table and toast (common/shortcuts.h,
// docs/common/graphics/presentation.md): chords by name, matched with
// exactly their modifiers, the defaults and the player's settings.
//
//   reluva-tests common.unit.shortcuts

#include "common/events.h"
#include "common/settings.h"
#include "common/shortcuts.h"
#include "tests/support/test.h"

#include <filesystem>

using namespace reluva;
using shortcuts::Action;
using shortcuts::Chord;

namespace {

void testNames() {
    CHECK(shortcuts::parse("Ctrl+F5") == (Chord{key::kF1 + 4, keymod::kCtrl}));
    CHECK(shortcuts::parse("alt+enter") == (Chord{key::kReturn, keymod::kAlt}));
    CHECK(shortcuts::parse("PrintScreen") == (Chord{key::kPrintScreen, 0}));
    CHECK(shortcuts::parse("Ctrl+Shift+p") == (Chord{'p', keymod::kCtrl | keymod::kShift}));
    CHECK(shortcuts::parse("F10") == (Chord{key::kF1 + 9, 0}));
    // Not understood, or none: no chord.
    for (const char *none : {"", "off", "Ctrl+", "Hyper+F1", "F13", "Ctrl+Fish"})
        CHECK(shortcuts::parse(none).empty());
    // Names back, as parse takes them.
    for (const char *n : {"Ctrl+F5", "Alt+Enter", "F12", "PrintScreen", "Pause", "Ctrl+Alt+Shift+Z", "Shift+7"})
        CHECK(shortcuts::name(shortcuts::parse(n)) == n);
    CHECK(shortcuts::name({}).empty());
}

void testMatching() {
    const shortcuts::Table t;
    CHECK(t.match(key::kF1 + 4, keymod::kCtrl) == Action::kReturnToLauncher);
    CHECK(t.match(key::kReturn, keymod::kAlt) == Action::kFullscreen);
    CHECK(t.match(key::kF1 + 11, 0) == Action::kScreenshot);
    CHECK(t.match(key::kPause, 0) == Action::kPause);
    // Exactly its modifiers: the game keeps Ctrl+F12, Ctrl+Shift+F5 and Alt+Shift+Enter.
    CHECK(!t.match(key::kF1 + 11, keymod::kCtrl) && !t.match(key::kF1 + 4, keymod::kCtrl | keymod::kShift));
    CHECK(!t.match(key::kReturn, keymod::kAlt | keymod::kShift) && !t.match(key::kF1 + 4, 0));
    CHECK(!t.match(0, 0) && t.chord(Action::kNextPixels).empty() && t.chord(Action::kNextAspect).empty());
    // A chord bound again moves.
    shortcuts::Table u;
    u.bind(Action::kNextPixels, {key::kF1 + 11, 0});
    CHECK(u.match(key::kF1 + 11, 0) == Action::kNextPixels && u.chord(Action::kScreenshot).empty());
    u.bind(Action::kNextPixels, {});
    CHECK(!u.match(key::kF1 + 11, 0));
}

void testSettings() {
    shortcuts::Table t = shortcuts::Table::fromSettings({{settings::kScreenshotKey, "PrintScreen"},
                                                         {settings::kShortcutPixels, "Ctrl+F9"},
                                                         {settings::kShortcutAspect, "Ctrl+F10"}});
    CHECK(t.match(key::kPrintScreen, 0) == Action::kScreenshot && !t.match(key::kF1 + 11, 0));
    CHECK(t.match(key::kF1 + 8, keymod::kCtrl) == Action::kNextPixels);
    CHECK(t.match(key::kF1 + 9, keymod::kCtrl) == Action::kNextAspect);
    // Off, unset, and one naming another's chord.
    t = shortcuts::Table::fromSettings(
        {{settings::kScreenshotKey, "off"}, {settings::kShortcutPixels, "Ctrl+F5"}, {settings::kShortcutAspect, ""}});
    CHECK(t.chord(Action::kScreenshot).empty() && t.chord(Action::kNextPixels).empty());
    CHECK(t.match(key::kF1 + 4, keymod::kCtrl) == Action::kReturnToLauncher && t.chord(Action::kNextAspect).empty());
    CHECK(shortcuts::Table::fromSettings({}).match(key::kF1 + 11, 0) == Action::kScreenshot);
}

void testToast() {
    shortcuts::Toast toast;
    CHECK(toast.visible(0) == nullptr);
    toast.show("Pixels: Sharp", 1000);
    CHECK(toast.visible(999) == nullptr && toast.visible(1000) && *toast.visible(2999) == "Pixels: Sharp");
    CHECK(toast.visible(3000) == nullptr);
    toast.show("Aspect: Auto", 2500);
    CHECK(*toast.visible(3000) == "Aspect: Auto");
}

} // namespace

static const test::Suite kSuite("common.unit.shortcuts",
                                {{"names", [](const std::filesystem::path &) { testNames(); }},
                                 {"matching", [](const std::filesystem::path &) { testMatching(); }},
                                 {"settings", [](const std::filesystem::path &) { testSettings(); }},
                                 {"toast", [](const std::filesystem::path &) { testToast(); }}});
