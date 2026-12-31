// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A program with a small game folder, played by a test: its screen, someone
// at its keys and mouse, and its log.

#include "audio/mixer.h"
#include "common/stream.h"
#include "engines/tgb/program.h"

#include "tests/engines/tgb/game_writer.h"
#include "tests/support/test.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace reluva::tgb::test {

inline const char *const kKeyText = "made up"; // that the pictures' key is made from

/** A program with a game folder of its own, someone at its keys and mouse, and what it logs. */
class Played {
public:
    explicit Played(const std::filesystem::path &tmp, audio::Mixer *mixer = nullptr) : _tmp(tmp) {
        add("common/data/fonts/Test 12 (ansi).uft", writeFont());
        std::filesystem::create_directories(tmp / "game/ghost_hunter"); // which is looked for when it's named
        ProgramOptions options;
        options.game = tmp / "game";
        options.written = tmp / "written";
        options.mixer = mixer;
        options.key = crypto::sha256(reinterpret_cast<const uint8_t *>(kKeyText), std::strlen(kKeyText));
        options.host.log = [this](Machine::Tone, const std::string &line) { log += line + "\n"; };
        program = std::make_unique<Program>(std::move(options));
        _screen.create(kScreenWidth, kScreenHeight, PixelFormat::kRGBA32);
        run("setModPaths(\"common;ghost_hunter\"); $Gui::fontCacheDirectory = \"common/data/fonts\";"
            "createCanvas(\"Test\"); new GuiControlProfile(GuiDefaultProfile) { fontType = \"Test\"; fontSize = 12; };"
            "new GuiControlProfile(Back) { opaque = 1; fillColor = \"10 20 30\"; };"
            "new GuiControl(Page) { profile = Back; };");
    }

    void add(const std::string &name, const Bytes &file) const {
        const std::filesystem::path path = _tmp / "game" / name;
        std::filesystem::create_directories(path.parent_path());
        CHECK(writeFile(path, file));
    }
    std::string run(const std::string &text) const { return program->machine().evaluate(text); }

    void wait(uint32_t milliseconds) {
        constexpr uint32_t kFrame = 20;
        for (uint32_t passed = 0; passed < milliseconds; passed += kFrame) {
            program->advance(kFrame);
            program->draw(_screen);
        }
    }
    Colour at(int x, int y) {
        program->draw(_screen);
        const uint8_t *const pixel = _screen.row(y) + ptrdiff_t(x) * 4;
        return {pixel[0], pixel[1], pixel[2], pixel[3]};
    }

    void mouse(EventType type, int clicks = 1) const {
        Event event;
        event.type = type;
        event.mouseX = _x;
        event.mouseY = _y;
        event.clicks = clicks;
        event.button = type == EventType::kMouseMove ? MouseButton::kNone : MouseButton::kLeft;
        program->handle(event);
    }
    void move(int x, int y) {
        _x = x;
        _y = y;
        mouse(EventType::kMouseMove);
    }
    void key(uint32_t key, uint16_t modifiers = 0) const {
        for (const EventType type : {EventType::kKeyDown, EventType::kKeyUp}) {
            Event event;
            event.type = type;
            event.key = key;
            event.mods = modifiers;
            program->handle(event);
        }
    }
    void type(const std::string &text) const {
        for (const char character : text) {
            Event event;
            event.type = EventType::kTextInput;
            event.text[0] = character;
            program->handle(event);
        }
    }

    /** One of xdotool's lines, those of controls.cs. */
    void step(const std::string &line) {
        static const std::map<std::string, uint32_t> kKeys = {
            {"Left", key::kLeft},     {"BackSpace", key::kBackspace}, {"Home", key::kHome}, {"Delete", key::kDelete},
            {"End", key::kEnd},       {"Return", key::kReturn},       {"Tab", key::kTab},   {"shift+Tab", key::kTab},
            {"Escape", key::kEscape},
        };
        std::istringstream words(line);
        std::string what;
        std::string value;
        words >> what >> value;
        if (what == "mousemove") {
            int y = 0;
            words >> y;
            move(std::stoi(value), y);
        } else if (what == "mousedown") {
            mouse(EventType::kMouseDown);
        } else if (what == "mouseup") {
            mouse(EventType::kMouseUp);
        } else if (what == "click") {
            for (int click = 1; click <= (value == "--repeat" ? 2 : 1); click++) {
                mouse(EventType::kMouseDown, click);
                mouse(EventType::kMouseUp, click);
            }
        } else if (what == "type") {
            type(value);
        } else if (what == "key") {
            key(kKeys.at(value), value.starts_with("shift") ? keymod::kShift : uint16_t(0));
        }
    }

    std::unique_ptr<Program> program;
    std::string log;

private:
    std::filesystem::path _tmp;
    Surface _screen;
    int _x = 0;
    int _y = 0;
};

inline std::string readText(const std::filesystem::path &path) {
    std::vector<uint8_t> file;
    CHECK(readFile(path, file));
    std::string text(file.begin(), file.end());
    std::erase(text, '\r'); // as Git may have added
    return text;
}

/**
 * A script of pages of ours, page1() and on, each with a step of $do after
 * it, that the original program was taken through too: what it said, in the
 * lines that start with **, has to be the original's, <name>.log.
 */
inline void playAsProgram(Played &played, const std::string &name) {
    const std::filesystem::path data = RELUVA_SOURCE_DIR "/tests/engines/tgb/data/scripts";
    const std::string text = readText(data / (name + ".cs"));
    played.add("ghost_hunter/" + name + ".cs", Bytes(text.begin(), text.end()));
    CHECK(played.program->machine().runFile("ghost_hunter/" + name + ".cs"));
    played.run("Canvas.setContent(Page);");
    const int pages = std::stoi(played.run("return $pages;"));
    for (int n = 1; n <= pages; n++) {
        const std::string number = std::to_string(n);
        if (played.program->machine().findFunction("page" + number))
            played.program->machine().call("page" + number, {});
        played.wait(100);
        played.step(played.run("return $do[" + number + "];"));
        // Longer than two clicks may be apart.
        played.wait(600);
    }
    std::string ours;
    std::istringstream lines(played.log);
    for (std::string line; std::getline(lines, line);)
        if (line.starts_with("** "))
            ours += line + "\n";
    const std::string theirs = readText(data / (name + ".log"));
    CHECK(!theirs.empty() && ours == theirs);
    if (ours != theirs)
        std::printf("ours:\n%s\nthe program's:\n%s\n", played.log.c_str(), theirs.c_str());
}

} // namespace reluva::tgb::test
