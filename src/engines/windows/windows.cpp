// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Windows: the engine for Windows games that need no work of their own,
// each played by its record (docs/engines/windows/README.md): its
// MetaEngine, and the Engine that shows its program's frames.

#include "audio/game_audio.h"
#include "audio/mixer.h"
#include "audio/midi_choice.h"
#include "common/settings.h"
#include "engines/engine.h"
#include "engines/hosted_machine.h"
#include "engines/windows/host.h"
#include "engines/windows/records.h"

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace reluva::windows {

namespace {

/** The game's program played, its frames shown and the player's input passed on, until it ends or is left. */
class WindowsEngine : public Engine {
public:
    WindowsEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        const GameRecord *record = findRecord(_target.gameId, _target.path);
        if (!record)
            return Error::fail("The game's files in " + _target.path.string() +
                               " aren't the release Reluva knows. Use Verify Game Files to see which.");
        HostSetup setup = setupFor(*record, _target.path, _target.savePath);
        setup.machine = hostedMachine(_target.settings);
        setup.textures = textureDetail(_target.settings);
        setup.voodoo = voodooBoard(setup.parts, _target.settings);
        setup.voodooPipeline = miniGlByPipeline(_target.settings);
        // Without an audio device nothing is heard; the game still plays.
        audio::GameAudio sound(_sys, _target.settings);
        setup.mixer = sound.heard();
        if (const Error e = audio::midi_choice::instruments(_target.settings, audio::midi_choice::kGeneral, setup.midi))
            _sys.showError("Music Instruments", e.message + "\n\nThe music plays on Reluva's own instruments instead.");
        return play(setup);
    }

private:
    Error play(const HostSetup &setup) {
        x86::HostedProgram program(runnerOptions());
        program.start([&program, &setup] { return runHosted(program, setup); });
        // Losing focus stops the program and its clock, not only the frames shown.
        struct PauseScope {
            System &sys;
            x86::HostedProgram &program;
            ~PauseScope() {
                sys.setPauseHandshake({});
                program.pause(false);
            }
        } pauseScope{_sys, program};
        _sys.setPauseHandshake([&program](bool suspend) { return program.pause(suspend); });
        // The player's Game Speed, followed while it runs.
        struct SpeedScope {
            System &sys;
            ~SpeedScope() { sys.offerGameSpeed(false); }
        } speedScope{_sys};
        _sys.offerGameSpeed(true);
        int width = 640;
        int height = 480;
        Surface screen;
        auto resize = [&] {
            _sys.initGraphics(width, height, PixelFormat::kRGBA32);
            screen.create(width, height, PixelFormat::kRGBA32);
        };
        resize();
        _sys.setWindowTitle("Reluva - " + _target.description);
        _sys.updateScreen(screen); // black while it loads
        x86::HostedProgram::Frame frame;
        while (true) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher) {
                    if (confirmQuit(ev.type == EventType::kReturnToLauncher))
                        return Error::success();
                    continue;
                }
                program.input(ev);
            }
            program.setSpeed(_sys.gameSpeed());
            if (program.frame(frame)) {
                if (frame.width != width || frame.height != height) {
                    width = frame.width;
                    height = frame.height;
                    resize();
                }
                // 0xAARRGGBB to R, G, B, A in memory.
                for (int y = 0; y < height; ++y) {
                    uint8_t *row = screen.row(y);
                    for (int x = 0; x < width; ++x, row += 4) {
                        const uint32_t v = frame.pixels[size_t(y) * size_t(width) + size_t(x)];
                        row[0] = uint8_t(v >> 16);
                        row[1] = uint8_t(v >> 8);
                        row[2] = uint8_t(v);
                        row[3] = 255;
                    }
                }
                _sys.setFrameLooked(frame.looked);
                _sys.updateScreen(screen);
            }
            if (const std::string out = program.takeOutput(); !out.empty())
                std::fputs(out.c_str(), stderr);
            bool ended = false;
            std::string error;
            if (program.finished(ended, error))
                return error.empty() ? Error::success()
                                     : Error::fail("The game went where Reluva can't follow it yet, and stopped "
                                                   "(what it hadn't saved is lost): " +
                                                   error);
            _sys.delayMillis(5);
        }
    }

    // Asked first, as what the game hasn't saved would be lost.
    bool confirmQuit(bool toLauncher) {
        return _sys.confirmQuit(_target.description +
                                    " is still running. What the game hasn't saved will be lost.\n\n" +
                                    (toLauncher ? "Return to the launcher anyway?" : "Quit anyway?"),
                                toLauncher);
    }

    System &_sys;
    GameTarget _target;
};

const GameRecord *recordById(const std::string &gameId) {
    for (const GameRecord &r : gameRecords())
        if (r.gameId == gameId)
            return &r;
    return nullptr;
}

/** The engine as the launcher sees it: each game by its record. */
class WindowsMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "windows"; }
    const char *name() const override { return "Windows"; }
    bool runsSeveralGames() const override { return true; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        return detectFromTable(id(), detectionTable(), dir);
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        const GameRecord *r = recordById(gameId);
        if (!r)
            return {};
        const bool known = findRecord(gameId, dir) != nullptr;
        return {r->name, "", known ? r->release : "", known ? "English" : ""};
    }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        const GameRecord *r = recordById(gameId);
        return r ? r->icons : std::vector<std::string>();
    }

    std::vector<GameDocument> documents(const std::string &gameId) const override {
        const GameRecord *r = recordById(gameId);
        return r ? r->documents : std::vector<GameDocument>();
    }

    // A game with a Voodoo: its board and its video filter, which the
    // MiniGL's frames go through, and what draws the MiniGL's triangles.
    std::vector<GameOption> options(const std::string &gameId, const std::filesystem::path & /*dir*/) const override {
        const GameRecord *r = recordById(gameId);
        if (!r || !(r->parts & kVoodooOpenGl))
            return {};
        GameOption board;
        board.key = settings::kGlideBoard;
        board.label = "Glide Board";
        board.tooltip =
            "With the game's 3dfx OpenGL: the 3dfx board its MiniGL shows its picture through. A Voodoo "
            "Graphics, the MiniGL's own, unless another is chosen; the Voodoo Graphics has no video filter.";
        board.choices = {{"", "Voodoo Graphics"},
                         {"voodoo2", "Voodoo2"},
                         {"voodoo2,sli=on", "Two Voodoo2s in SLI"},
                         {"banshee", "Voodoo Banshee"},
                         {"voodoo3", "Voodoo3"}};
        GameOption filter;
        filter.key = settings::kGlideVideoFilter;
        filter.label = "Glide Video Filter";
        filter.tooltip =
            "With the game's 3dfx OpenGL: the Voodoo2's, Banshee's or Voodoo3's filter over the dither, as "
            "the picture leaves the board.";
        filter.choices = {{"off", "Off"}, {"on", "On"}};
        GameOption drawing;
        drawing.key = settings::kMiniGlDrawing;
        drawing.label = "MiniGL Drawing";
        drawing.tooltip =
            "With the game's 3dfx OpenGL: what draws its triangles. Direct3D's pixel code works in 8 bits a "
            "channel and keeps 16; the board's own pipeline draws the Voodoo's pixels, dither and all, and "
            "leaves to Direct3D what the board can't draw.";
        drawing.choices = {{"direct3d", "Direct3D"}, {"glide", "Voodoo Pipeline"}};
        return {board, filter, drawing};
    }

    // The machine the program is told of, as every engine hosting one offers.
    std::vector<GameOption> engineOptions() const override { return hostedMachineOptions(TimeStampCount::kByClock); }

    // Direct3D's and OpenGL's mipmapped textures, on the processor's rasterizer.
    GraphicsCapabilities graphicsCapabilities(const std::string & /*gameId*/) const override {
        GraphicsCapabilities c;
        c.textureDetail = true;
        return c;
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        const GameRecord *r = recordById(gameId);
        if (!r)
            return caps;
        caps.nativeControls = r->nativeControls;
        caps.nativeControlsNotice = r->nativeControlsNotice;
        caps.resumeRestriction = r->resumeRestriction;
        caps.pauseRestriction = r->pauseRestriction;
        caps.fpsRestriction = r->fpsRestriction;
        // midiOut, MCI's sequencer and DirectMusic, whichever the game uses.
        caps.midiSynth = audio::midi_choice::kGeneral;
        caps.gameSpeed = true;
        return caps;
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<WindowsEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::windows

namespace reluva {

const MetaEngine &windowsMetaEngine() {
    static const windows::WindowsMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
