// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Game++ command that runs the game's scripts by themselves.

#include "common/stream.h"
#include "common/text.h"
#include "devtools/tool.h"
#include "engines/gamepp/formats/script_libraries.h"
#include "engines/gamepp/game_files.h"
#include "engines/gamepp/host/script_commands.h"
#include "engines/gamepp/native_game.h"
#include "engines/gamepp/scene/paint.h"
#include "common/types.h"
#include "image/image.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace reluva::tool;
using namespace reluva::gamepp;
using reluva::Error;
using reluva::text::format;

// A line that calls a command, as the hosted game's log of them has it.
std::string calledOn(const ScriptFrame &frame, uint32_t number, const std::map<uint32_t, ScriptLibrary> &libraries) {
    const ScriptLine &line = frame.routine->lines[number];
    if (line.words.empty() || (line.library < kFirstType && line.library != kMessageArgument && line.library != kRun))
        return "";
    std::string library = format("%x", line.library);
    std::string command = format("%x", line.words[0]);
    const auto it = libraries.find(line.library);
    if (it != libraries.end()) {
        if (!it->second.name.empty())
            library = it->second.name;
        const auto named = it->second.commands.find(line.words[0]);
        if (named != it->second.commands.end() && !named->second.name.empty())
            command = named->second.name;
    }
    return format("%s / %s %u %s: %s", frame.object->is->name().c_str(), frame.routine->name.c_str(), number,
                  library.c_str(), command.c_str());
}

constexpr int kPictureW = 640;
constexpr int kPictureH = 480;

// What's done to the game at a frame: "40:click 240,145", "50:key 27" or
// "60:type NAME"; with "2@" before it, to the second of several.
struct Action {
    size_t pc = 1;
    int frame = 0;
    std::string what;
    std::string with;
};

bool readAction(const std::string &text, Action &out) {
    const size_t at = text.find('@');
    const bool isNumbered = at != std::string::npos && at < text.find(':');
    const std::string s = isNumbered ? text.substr(at + 1) : text;
    const auto pc = size_t(isNumbered ? std::max(1, std::atoi(text.c_str())) : 1);
    const size_t colon = s.find(':');
    const size_t space = s.find(' ');
    if (colon == std::string::npos || space == std::string::npos || space < colon)
        return false;
    out = {pc, std::atoi(s.c_str()), s.substr(colon + 1, space - colon - 1), s.substr(space + 1)};
    return out.what == "click" || out.what == "rclick" || out.what == "move" || out.what == "key" || out.what == "type";
}

void act(NativeGame &game, const Action &action) {
    if (action.what == "type") {
        for (const char c : action.with)
            game.type(uint8_t(c));
    } else if (action.what == "key") {
        const auto key = uint32_t(std::atoi(action.with.c_str()));
        game.pressKey(key, true, {});
        game.pressKey(key, false, {});
    } else {
        const size_t comma = action.with.find(',');
        const auto y = comma == std::string::npos ? 0.0f : float(std::atof(action.with.c_str() + comma + 1));
        game.moveMouse(float(std::atof(action.with.c_str())) / (kPictureW - 1), y / (kPictureH - 1));
        if (action.what != "move") {
            const auto button = action.what == "click" ? NativeGame::Button::kLeft : NativeGame::Button::kRight;
            game.pressMouse(button, true);
            game.pressMouse(button, false);
        }
    }
}

bool writePicture(NativeGame &game, const GameFiles &files, const std::string &path) {
    game.draw();
    TextureStore textures(files);
    reluva::Surface screen;
    screen.create(kPictureW, kPictureH, reluva::PixelFormat::kRGBA32);
    paint(screen, game.views(), textures);
    for (const std::string &name : textures.missing())
        std::fprintf(stderr, "no texture %s\n", name.c_str());
    const reluva::image::Image out{screen.w, screen.h, screen.pixels};
    return reluva::writeFile(path, reluva::image::encodePng(out));
}

// The second PC's "x.png" is "x-2.png".
std::string numbered(const std::string &path, size_t pc) {
    const size_t dot = path.rfind('.');
    return pc == 1 || path.empty()    ? path
           : dot == std::string::npos ? path + format("-%zu", pc)
                                      : path.substr(0, dot) + format("-%zu", pc) + path.substr(dot);
}

void printMissing(const ScriptMachine &machine) {
    std::vector<std::pair<uint64_t, std::string>> missing;
    for (const auto &[what, count] : machine.unsupported())
        missing.emplace_back(count, what);
    std::stable_sort(missing.begin(), missing.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    for (const auto &[count, what] : missing)
        std::printf("%8llu %s\n", static_cast<unsigned long long>(count), what.c_str());
}

int cmdRun(int argc, char **argv) {
    const char *saves = "";
    const char *picture = nullptr;
    size_t pcs = 1;
    std::vector<Action> actions;
    bool log = false;
    bool movies = false;
    bool good = argc >= 4;
    for (int i = 4; i < argc && good; ++i) {
        const bool more = i + 1 < argc;
        if (std::strcmp(argv[i], "-log") == 0)
            log = true;
        else if (std::strcmp(argv[i], "-movies") == 0)
            movies = true;
        else if (std::strcmp(argv[i], "-png") == 0 && more)
            picture = argv[++i];
        else if (std::strcmp(argv[i], "-saves") == 0 && more)
            saves = argv[++i];
        else if (std::strcmp(argv[i], "-pcs") == 0 && more)
            pcs = size_t(std::clamp(std::atoi(argv[++i]), 1, 4));
        else if (std::strcmp(argv[i], "-do") == 0 && more)
            good = readAction(argv[++i], actions.emplace_back());
        else
            good = false;
    }
    if (!good) {
        std::fprintf(stderr, "usage: reluva-tool gamepp run <game folder> <frames> [-log] [-png file] [-saves folder] "
                             "[-pcs n] [-movies] [-do \"frame:click x,y\"]...\n");
        return 2;
    }
    GameFiles files;
    Error err = files.open(argv[2]);
    const auto network = reluva::net::LoopbackNetwork::create();
    std::vector<std::unique_ptr<NativeGame>> games;
    for (size_t pc = 1; pc <= pcs && !err; ++pc) {
        NativeGame &game = *games.emplace_back(std::make_unique<NativeGame>(files));
        err = game.start(*saves ? numbered(saves, pc) : saves);
        if (!err && movies)
            game.showMovies();
        if (!err && pcs > 1)
            game.setNetwork({[&](uint16_t port) { return network->open(port); }, nullptr});
    }
    if (err) {
        std::fprintf(stderr, "%s: %s\n", argv[2], err.message.c_str());
        return 1;
    }
    std::map<uint32_t, ScriptLibrary> libraries;
    ScriptMachine &machine = games.front()->machine();
    if (log) {
        if (Error named = readScriptLibraries(argv[2], libraries))
            std::fprintf(stderr, "no names for the commands: %s\n", named.message.c_str());
        machine.watch = [&](const ScriptFrame &frame, uint32_t line) {
            if (const std::string text = calledOn(frame, line, libraries); !text.empty())
                std::printf("%s\n", text.c_str());
        };
    }
    const int frames = std::atoi(argv[3]);
    for (int i = 0; i < frames * ScriptMachine::kStepsAFrame && !machine.ended(); ++i)
        for (size_t pc = 1; pc <= pcs; ++pc) {
            NativeGame &game = *games[pc - 1];
            for (const Action &a : actions)
                if (a.pc == pc && a.frame * ScriptMachine::kStepsAFrame == i)
                    act(game, a);
            game.draw();
            game.step();
        }
    std::printf("%zu objects after %d frames; %zu things not done\n", machine.objects().size(), frames,
                machine.unsupported().size());
    printMissing(machine);
    for (size_t pc = 1; pc <= pcs; ++pc) {
        NativeGame &game = *games[pc - 1];
        if (pcs > 1) {
            const NetGame &net = game.netGame();
            std::printf("PC %zu: player %u of %zu, frame %u, %u frames apart\n", pc, net.me(),
                        net.agreed().players.size(), net.frame(), net.framesApart());
        }
        if (picture && !writePicture(game, files, numbered(picture, pc)))
            return 1;
    }
    return 0;
}

// An operator is there if working one out on zeros says nothing's missing.
bool hasOperator(ScriptMachine &machine, ScriptObject &object, const ScriptUse &use) {
    ScriptFrame frame;
    frame.object = &object;
    frame.routine = object.is->firstState();
    const uint32_t zero = use.library << 16 | kValue;
    std::vector<uint32_t> words = {zero, 0, 0, use.library << 16 | use.number};
    for (int i = 0; i < 4; ++i)
        words.insert(words.end(), {zero, 0, 0});
    const std::string missing = format("operator %x/%x", use.library, use.number);
    machine.evaluate(frame, words);
    return !machine.unsupported().contains(missing);
}

// The objects a name is for: its folder, all those under a folder, or the
// last part of one. With each, those it inherits from.
std::vector<const ScriptTemplate *> objectsNamed(ScriptTemplates &templates, const GameFiles &files,
                                                 const std::string &name) {
    std::vector<const ScriptTemplate *> out;
    for (const RpkArchive::Entry &e : files.main().entries()) {
        if (fileName(e.name) != "code.bin")
            continue;
        const std::string folder = folderOf(e.name);
        if (folder != name && !folder.starts_with(name + "/") && !folder.ends_with("/" + name))
            continue;
        for (const ScriptTemplate *t = templates.find(folder); t; t = t->parent())
            out.push_back(t);
    }
    return out;
}

int cmdCommands(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool gamepp commands <game folder> <object>...\n");
        return 2;
    }
    GameFiles files;
    NativeGame game(files);
    ScriptWords words;
    Error err = files.open(argv[2]);
    if (!err)
        err = game.start("");
    if (!err)
        err = readScriptLibraries(argv[2], words.libraries);
    if (err) {
        std::fprintf(stderr, "%s: %s\n", argv[2], err.message.c_str());
        return 1;
    }
    ScriptMachine &machine = game.machine();
    std::vector<const ScriptTemplate *> from;
    std::map<ScriptUse, uint64_t> uses;
    for (int i = 3; i < argc; ++i) {
        const std::vector<const ScriptTemplate *> named = objectsNamed(machine.templates(), files, argv[i]);
        if (named.empty())
            std::fprintf(stderr, "no object %s\n", argv[i]);
        for (const ScriptTemplate *t : named)
            if (std::find(from.begin(), from.end(), t) == from.end()) {
                from.push_back(t);
                countUses(t->script(), words, uses);
            }
    }
    size_t done = 0;
    for (const auto &[use, count] : uses) {
        const bool is = use.isOperator ? hasOperator(machine, *machine.objects().front(), use)
                                       : machine.hasCommand(use.library, use.number);
        done += is;
        const ScriptLibrary &library = words.libraries[use.library];
        const std::map<uint32_t, ScriptFunction> &functions = use.isOperator ? library.operators : library.commands;
        const auto it = functions.find(use.number);
        const ScriptFunction function = it != functions.end() ? it->second : ScriptFunction();
        std::printf("%s %x %x at %x x%llu %s %s: %s\n", use.isOperator ? "operator" : "command", use.library,
                    use.number, function.address, static_cast<unsigned long long>(count), is ? "done" : "not",
                    library.name.c_str(), function.name.c_str());
    }
    std::printf("%zu commands and operators of %zu objects, %zu done\n", uses.size(), from.size(), done);
    return 0;
}

const Commands kCommands(
    "gamepp",
    {{"commands", "<game folder> <object>...",
      "the commands and operators in some objects' scripts, given by their folders, by a folder "
      "they're all in, or by its last part: each one's library, number, address in the game's "
      "program and how many lines have it, and whether Reluva does it",
      cmdCommands},
     {"run",
      "<game folder> <frames> [-log] [-png file] [-saves folder] [-pcs n] [-movies] [-do \"frame:click x,y\"]...",
      "the game's scripts by themselves from their start: what they ask for that isn't done yet; "
      "-log gives every command they come to, -png what they show at the end, -saves is where the "
      "players and options are kept, and -do clicks, or rclicks with the right button, or with key 27 or type NAME uses the keyboard; "
      "-movies shows the cut scenes, which are over at once otherwise, and "
      "-pcs is so many of them in one network, of which 2@frame:... is done to the second",
      cmdRun}});

} // namespace
