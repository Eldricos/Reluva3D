// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/fs.h"
#include "common/log.h"
#include "engines/zero/swbf/shell_state.h"

namespace reluva::zero::swbf {

namespace {

void addFilmFunctions(ScriptHost &host, ShellState &state, FilmPlayer &films) {
    host.add("ScriptCB_OpenMovie", [&state, &films](const ScriptArgs &args) -> ScriptResults {
        const auto file = fs::findFile(state.data, fs::normalizeDosPath(args.text(0)));
        if (Error err = file ? films.open(*file) : Error::fail("There's no file " + args.text(0)))
            log::warning("%s", err.message.c_str());
        return {};
    });
    host.add("ScriptCB_CloseMovie", [&films](const ScriptArgs &) -> ScriptResults {
        films.close();
        return {};
    });
    host.add("ScriptCB_PlayMovie", [&films](const ScriptArgs &args) -> ScriptResults {
        const InterfaceRect rect{args.number(3), args.number(4), args.number(3) + args.number(5),
                                 args.number(4) + args.number(6)};
        films.play(args.text(0), args.number(1) != 0, args.text(2), rect);
        return {};
    });
    host.add("ScriptCB_StopMovie", [&films](const ScriptArgs &) -> ScriptResults {
        films.stop();
        return {};
    });
    host.add("ScriptCB_IsMoviePlaying", [&films](const ScriptArgs &) -> ScriptResults { return {films.isPlaying()}; });
    host.add("ScriptCB_AreMoviePropertiesPlaying",
             [&films](const ScriptArgs &args) -> ScriptResults { return {films.isPlayingOrNext(args.text(0))}; });
    host.add("ScriptCB_IsPropertyPlayingNow",
             [&films](const ScriptArgs &args) -> ScriptResults { return {films.isPlayingNow(args.text(0))}; });
    host.add("ScriptCB_SetMovieAudioBus", [&state](const ScriptArgs &args) -> ScriptResults {
        state.filmBus = args.text(0);
        return {};
    });
}

} // namespace

void addMediaFunctions(ScriptHost &host, ShellState &state, SoundPlayer &sounds, FilmPlayer &films) {
    addFilmFunctions(host, state, films);
    host.add("ScriptCB_SndPlaySound", [&sounds](const ScriptArgs &args) -> ScriptResults {
        if (const std::string name = args.text(0); !name.empty() && !sounds.play(name))
            log::debug(1, "There's no sound %s", name.c_str());
        return {};
    });
    host.add("ScriptCB_SndBusFade", [&sounds](const ScriptArgs &args) -> ScriptResults {
        // The bus, what to and how long; or what from, too (0x42b140).
        const bool from = args.count() >= 4;
        sounds.fadeBus(args.text(0), args.number(1), args.number(2), from ? args.number(3) : -1);
        return {};
    });
    host.add("ScriptCB_SetShellMusic", [&sounds](const ScriptArgs &args) -> ScriptResults {
        sounds.setMusic(args.text(0));
        return {};
    });
    host.add("ScriptCB_IsShellMusicPlaying",
             [&sounds](const ScriptArgs &args) -> ScriptResults { return {sounds.isMusic(args.text(0)) ? 1 : 0}; });
    host.add("ScriptCB_SetShellMusicInterval", [&sounds](const ScriptArgs &args) -> ScriptResults {
        sounds.setMusicInterval(args.number(0, 10));
        return {};
    });
    host.add("ScriptCB_ShellPlayDelayedStream", [&sounds](const ScriptArgs &args) -> ScriptResults {
        sounds.playLater(args.text(0), int(args.number(1)), args.number(2));
        return {};
    });
    const auto open = [&sounds](const ScriptArgs &args) -> ScriptResults {
        const int number = sounds.streamNumber(args.text(1));
        return number ? ScriptResults{number} : ScriptResults{};
    };
    const auto stop = [&sounds](const ScriptArgs &args) -> ScriptResults {
        sounds.stopStream(int(args.number(0)));
        return {};
    };
    const auto play = [&sounds](const ScriptArgs &args) -> ScriptResults { return {sounds.play(args.text(1))}; };
    for (const std::string start : {"", "ScriptCB_"}) {
        host.add(start + "OpenAudioStream", open);
        host.add(start + "StopAudioStream", stop);
        host.add(start + "PlayAudioStreamUsingProperties", play);
    }
    host.add("ScriptCB_SoundEnable", [&sounds](const ScriptArgs &) -> ScriptResults {
        sounds.setEnabled(true);
        return {};
    });
    host.add("ScriptCB_SoundDisable", [&sounds](const ScriptArgs &) -> ScriptResults {
        sounds.setEnabled(false);
        return {};
    });
}

} // namespace reluva::zero::swbf
