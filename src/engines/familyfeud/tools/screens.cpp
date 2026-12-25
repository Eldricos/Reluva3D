// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Family Feud command for its screens: games watched, by a
// script of the players' keys and the clock, for holding every picture
// against the original's (docs/engines/familyfeud/REVERSE_ENGINEERING.md).

#include "common/stream.h"
#include "common/zip.h"
#include "devtools/tool.h"
#include "engines/familyfeud/game_data.h"
#include "engines/familyfeud/record_files.h"
#include "engines/familyfeud/tools/script.h"
#include "engines/familyfeud/ui/show.h"
#include "image/image.h"

#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

namespace {

using namespace reluva::tool;
using namespace reluva::familyfeud;

/**
 * A host whose keys and clock are a script's, and whose time takes none. It
 * prints each thing the game does in turn, a wait or a key with a checksum
 * of the picture then. The player leaves at the script's end.
 */
class ScriptedHost : public Host {
public:
    /** @param pictures Where each picture that's shown goes as a .png, numbered by its line; nowhere if empty. */
    ScriptedHost(Script &script, std::filesystem::path pictures) : _script(script), _pictures(std::move(pictures)) {}

    bool left() const override { return _left; }
    void wait(const reluva::Surface &picture, int sixteenths) override {
        show("wait " + std::to_string(sixteenths), picture);
    }
    Key key(const reluva::Surface &picture, Asked /*asked*/) override {
        show("key", picture);
        return next("key").value_or(kOtherKey);
    }
    std::optional<Key> pressed(const reluva::Surface & /*picture*/, Asked /*asked*/) override {
        say("pressed");
        const auto pressed = next("pressed");
        return pressed == 0 ? std::nullopt : pressed;
    }
    void play(TuneId tune) override { say(std::string("tune ") + Program::tuneName(tune)); }
    void silence() override { say("silence"); }
    void startClock() override { say("clock starts"); }
    void stopClock() override { say("clock stops"); }
    uint16_t ticks() const override {
        say("ticks");
        return uint16_t(next("ticks").value_or(0));
    }

private:
    std::optional<int> next(const std::string &word) const {
        _left = _left || _script.atEnd();
        return _left ? std::nullopt : std::optional(_script.needNumber(word));
    }
    void say(const std::string &what) const {
        if (_left)
            return;
        ++_line;
        std::printf("%s\n", what.c_str());
    }
    void show(const std::string &what, const reluva::Surface &picture) {
        char sum[16];
        std::snprintf(sum, sizeof(sum), " %08x", reluva::crc32(picture.pixels.data(), picture.pixels.size()));
        say(what + sum);
        if (_pictures.empty() || _left)
            return;
        reluva::image::Image image;
        image.w = picture.w;
        image.h = picture.h;
        for (const uint8_t pixel : picture.pixels) {
            const reluva::Color colour = kPalette[pixel];
            image.rgba.insert(image.rgba.end(), {colour.r, colour.g, colour.b, 255});
        }
        reluva::writeFile(_pictures / (std::to_string(_line) + ".png"), reluva::image::encodePng(image));
    }

    Script &_script;
    const std::filesystem::path _pictures;
    mutable int _line = 0;
    mutable bool _left = false;
};

int cmdWatch(int argc, char **argv) {
    std::vector<std::string> arguments(argv + 2, argv + argc);
    ShowOptions options;
    while (!arguments.empty() && arguments.back().starts_with("--")) {
        options.sound = options.sound && arguments.back() != "--off";
        options.mono = options.mono || arguments.back() == "--mono";
        arguments.pop_back();
    }
    if (arguments.size() != 2 && arguments.size() != 3) {
        std::fprintf(stderr, "usage: reluva-tool familyfeud watch <game folder> <script> [<folder for pictures>] "
                             "[--off] [--mono]\n");
        return 2;
    }
    GameData data;
    reluva::Error err = data.open(arguments[0]);
    if (!err) {
        Records records = RecordFiles(arguments[0], {}).load();
        Script script(arguments[1]);
        ScriptedHost host(script, arguments.size() == 3 ? arguments[2] : "");
        err = Show(host, data, options, records, RecordFiles(arguments[0], {})).run();
        printRecords(records);
    }
    if (err)
        std::fprintf(stderr, "%s\n", err.message.c_str());
    return err ? 1 : 0;
}

const Commands kCommands("familyfeud",
                         {{"watch", "<game folder> <script> [<folder for pictures>] [--off] [--mono]",
                           "show whole games by a script of the players' keys and the clock: each picture's checksum, "
                           "wait and tune",
                           cmdWatch}});

} // namespace
